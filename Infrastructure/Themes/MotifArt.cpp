#include "MotifArt.h"

#include <QGuiApplication>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QSvgRenderer>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <cmath>
#include <list>
#include <set>

namespace tempest::motif {

namespace {

// schema/motif-allowlist.json of TempestThemes, allowlistVersion 1 (a test keeps them equal).
const QStringList kElements = {
    QStringLiteral("svg"), QStringLiteral("g"), QStringLiteral("defs"), QStringLiteral("path"), QStringLiteral("polygon"),
    QStringLiteral("polyline"), QStringLiteral("line"), QStringLiteral("rect"), QStringLiteral("circle"), QStringLiteral("ellipse"),
    QStringLiteral("linearGradient"), QStringLiteral("radialGradient"), QStringLiteral("stop"), QStringLiteral("clipPath"),
    QStringLiteral("text")};
const QStringList kAttributes = {
    QStringLiteral("id"), QStringLiteral("class"), QStringLiteral("viewBox"), QStringLiteral("xmlns"), QStringLiteral("transform"),
    QStringLiteral("d"), QStringLiteral("points"), QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("x1"), QStringLiteral("y1"),
    QStringLiteral("x2"), QStringLiteral("y2"), QStringLiteral("cx"), QStringLiteral("cy"), QStringLiteral("r"), QStringLiteral("rx"),
    QStringLiteral("ry"), QStringLiteral("fx"), QStringLiteral("fy"), QStringLiteral("width"), QStringLiteral("height"),
    QStringLiteral("offset"), QStringLiteral("gradientUnits"), QStringLiteral("gradientTransform"), QStringLiteral("fill"),
    QStringLiteral("fill-opacity"), QStringLiteral("fill-rule"), QStringLiteral("stroke"), QStringLiteral("stroke-width"),
    QStringLiteral("stroke-opacity"), QStringLiteral("stroke-dasharray"), QStringLiteral("stroke-dashoffset"),
    QStringLiteral("stroke-linecap"), QStringLiteral("stroke-linejoin"), QStringLiteral("stroke-miterlimit"),
    QStringLiteral("opacity"), QStringLiteral("stop-color"), QStringLiteral("stop-opacity"), QStringLiteral("clip-path"),
    QStringLiteral("font-family"), QStringLiteral("font-size"), QStringLiteral("font-weight"), QStringLiteral("text-anchor"),
    QStringLiteral("letter-spacing")};
const QStringList kPaint = {QStringLiteral("fill"), QStringLiteral("stroke"), QStringLiteral("stop-color"), QStringLiteral("clip-path")};
const QStringList kClasses = {
    QStringLiteral("tm-spin"), QStringLiteral("tm-spin-ccw"), QStringLiteral("tm-shard"), QStringLiteral("tm-wings"),
    QStringLiteral("tm-sun"), QStringLiteral("tm-grid-line"), QStringLiteral("tm-grid-d1"), QStringLiteral("tm-grid-d2"),
    QStringLiteral("tm-grid-d3"), QStringLiteral("tm-grid-d4"), QStringLiteral("tm-grid-d5"), QStringLiteral("tm-grid-d6"),
    QStringLiteral("tm-grid-d7"), QStringLiteral("tm-rail-flow"), QStringLiteral("tm-palm"), QStringLiteral("tm-neon"),
    QStringLiteral("tm-scanline"), QStringLiteral("tm-car"), QStringLiteral("tm-trails"), QStringLiteral("tm-slime"),
    QStringLiteral("tm-slime-slow")};
constexpr qsizetype kMaxBytes = 262144;
constexpr int kMaxElements = 2000;
constexpr double kWidth = 1280, kHeight = 900;
const QString kSvgNs = QStringLiteral("http://www.w3.org/2000/svg");
const QString kTarget = QStringLiteral("tempest-motif-part");

// Animations that move or fade an element. tm-rail-flow moves a dash pattern, which a picture
// cannot, so that part stays still; the grid delays only shift tm-grid-line.
const QSet<QString> kMoves = {
    QStringLiteral("tm-spin"), QStringLiteral("tm-spin-ccw"), QStringLiteral("tm-shard"), QStringLiteral("tm-wings"),
    QStringLiteral("tm-sun"), QStringLiteral("tm-grid-line"), QStringLiteral("tm-palm"), QStringLiteral("tm-scanline"),
    QStringLiteral("tm-car"), QStringLiteral("tm-trails"), QStringLiteral("tm-slime"), QStringLiteral("tm-slime-slow")};
const QSet<QString> kFades = {
    QStringLiteral("tm-shard"), QStringLiteral("tm-wings"), QStringLiteral("tm-sun"), QStringLiteral("tm-grid-line"),
    QStringLiteral("tm-neon"), QStringLiteral("tm-trails")};
// Not drawn themselves: the parts keep them, wherever they are.
const QSet<QString> kResources = {QStringLiteral("defs"), QStringLiteral("linearGradient"), QStringLiteral("radialGradient"),
                                  QStringLiteral("clipPath")};

struct Node {
    QString name;
    QList<std::pair<QString, QString>> attributes;
    QString text;
    std::list<Node> children; // a list: adding a child keeps the others where they are

    QString attribute(const QString &key) const
    {
        for (const auto &[k, v] : attributes)
            if (k == key)
                return v;
        return {};
    }
    QStringList classes() const { return attribute(QStringLiteral("class")).split(QLatin1Char(' '), Qt::SkipEmptyParts); }
    bool moves() const
    {
        for (const QString &c : classes())
            if (kMoves.contains(c) || c == QStringLiteral("tm-neon"))
                return true;
        return false;
    }
    bool transformed() const
    {
        for (const QString &c : classes())
            if (kMoves.contains(c))
                return true;
        return false;
    }
    bool faded() const
    {
        for (const QString &c : classes())
            if (kFades.contains(c))
                return true;
        return false;
    }
};

bool allowedValue(const QString &key, const QString &value)
{
    static const QRegularExpression local(QStringLiteral("^url\\(#[A-Za-z][A-Za-z0-9_-]*\\)$"));
    const QString lowered = value.toLower();
    if (lowered.contains(QStringLiteral("javascript:")) || lowered.contains(QStringLiteral("data:")))
        return false;
    if (lowered.contains(QStringLiteral("url(")))
        return kPaint.contains(key) && local.match(value.trimmed()).hasMatch();
    return true;
}

/// The art as a tree of allowed parts only, or false if it is not art a theme may have.
bool parse(const QByteArray &svg, Node &root)
{
    if (svg.size() > kMaxBytes)
        return false;
    QXmlStreamReader reader(svg);
    std::vector<Node *> open;
    int count = 0;
    bool started = false;
    while (!reader.atEnd()) {
        switch (reader.readNext()) {
        case QXmlStreamReader::DTD:
        case QXmlStreamReader::EntityReference:
            return false; // no entities or outside definitions
        case QXmlStreamReader::StartElement: {
            if (++count > kMaxElements)
                return false;
            const QString name = reader.name().toString();
            const bool foreign = !reader.namespaceUri().isEmpty() && reader.namespaceUri() != kSvgNs;
            if (foreign || !kElements.contains(name) || (started && open.empty())) {
                if (!started)
                    return false;
                reader.skipCurrentElement(); // left out with everything inside
                break;
            }
            Node node{.name = name};
            for (const QXmlStreamAttribute &a : reader.attributes()) {
                const QString key = a.qualifiedName().toString();
                const QString value = a.value().toString();
                if (!a.namespaceUri().isEmpty() || !kAttributes.contains(key) || key == QStringLiteral("xmlns") || !allowedValue(key, value))
                    continue;
                if (key == QStringLiteral("class")) {
                    QStringList kept;
                    for (const QString &c : value.split(QLatin1Char(' '), Qt::SkipEmptyParts))
                        if (kClasses.contains(c))
                            kept.append(c);
                    if (!kept.isEmpty())
                        node.attributes.append({key, kept.join(QLatin1Char(' '))});
                    continue;
                }
                node.attributes.append({key, value});
            }
            if (!started) {
                if (name != QStringLiteral("svg") || node.attribute(QStringLiteral("viewBox")).simplified() != QStringLiteral("0 0 1280 900"))
                    return false;
                root = std::move(node);
                open.push_back(&root);
                started = true;
            } else {
                open.back()->children.push_back(std::move(node));
                open.push_back(&open.back()->children.back());
            }
            break;
        }
        case QXmlStreamReader::EndElement:
            if (!open.empty())
                open.pop_back();
            break;
        case QXmlStreamReader::Characters:
            if (!open.empty() && open.back()->name == QStringLiteral("text") && !reader.isWhitespace())
                open.back()->text += reader.text().toString().left(200);
            break;
        default:
            break;
        }
    }
    return started && !reader.hasError();
}

void writeNode(QXmlStreamWriter &out, const Node &node, const std::set<const Node *> &skip)
{
    if (skip.contains(&node))
        return;
    out.writeStartElement(node.name);
    for (const auto &[k, v] : node.attributes)
        out.writeAttribute(k, v);
    if (!node.text.isEmpty())
        out.writeCharacters(node.text);
    for (const Node &child : node.children)
        writeNode(out, child, skip);
    out.writeEndElement();
}

void startRoot(QXmlStreamWriter &out, const Node &root)
{
    out.writeStartDocument();
    out.writeDefaultNamespace(kSvgNs);
    out.writeStartElement(QStringLiteral("svg"));
    for (const auto &[k, v] : root.attributes)
        out.writeAttribute(k, v);
}

/// Every gradient and clip path of the art, wherever it is, for a part to refer to.
void resources(const Node &node, QList<const Node *> &found)
{
    for (const Node &child : node.children) {
        if (child.name == QStringLiteral("defs"))
            for (const Node &inner : child.children)
                found.append(&inner);
        else if (kResources.contains(child.name))
            found.append(&child);
        else
            resources(child, found);
    }
}

/// The moving elements that are not inside another one, with the elements around them.
void moving(const Node &node, QList<const Node *> &around, QList<QList<const Node *>> &found)
{
    for (const Node &child : node.children) {
        if (kResources.contains(child.name))
            continue;
        around.append(&child);
        if (child.moves())
            found.append(around);
        else
            moving(child, around, found);
        around.removeLast();
    }
}

QByteArray partDocument(const Node &root, const QList<const Node *> &chain)
{
    QByteArray bytes;
    QXmlStreamWriter out(&bytes);
    startRoot(out, root);
    QList<const Node *> shared;
    resources(root, shared);
    if (!shared.isEmpty()) {
        out.writeStartElement(QStringLiteral("defs"));
        for (const Node *node : shared)
            writeNode(out, *node, {});
        out.writeEndElement();
    }
    for (qsizetype i = 0; i + 1 < chain.size(); ++i) {
        out.writeStartElement(chain[i]->name);
        for (const auto &[k, v] : chain[i]->attributes)
            if (k != QStringLiteral("id"))
                out.writeAttribute(k, v);
    }
    const Node &target = *chain.last();
    out.writeStartElement(target.name);
    out.writeAttribute(QStringLiteral("id"), kTarget);
    for (const auto &[k, v] : target.attributes) {
        if (k == QStringLiteral("id") || (k == QStringLiteral("transform") && target.transformed())
            || (k == QStringLiteral("opacity") && target.faded()))
            continue;
        out.writeAttribute(k, v);
    }
    if (!target.text.isEmpty())
        out.writeCharacters(target.text);
    const std::set<const Node *> once(shared.begin(), shared.end()); // already in <defs> above
    for (const Node &child : target.children)
        writeNode(out, child, once);
    out.writeEndElement();
    for (qsizetype i = 0; i + 1 < chain.size(); ++i)
        out.writeEndElement();
    out.writeEndElement();
    out.writeEndDocument();
    return bytes;
}

/// Where an animation turns and grows its element: CSS transform-origin with transform-box: fill-box.
QPointF originOf(const QStringList &classes, const QRectF &box)
{
    for (const QString &c : classes) {
        if (c == QStringLiteral("tm-palm") || c == QStringLiteral("tm-slime") || c == QStringLiteral("tm-slime-slow"))
            return {box.center().x(), box.bottom()};
        if (c == QStringLiteral("tm-trails"))
            return {box.center().x(), box.top()};
    }
    return box.center();
}

} // namespace

QList<MotifPart> split(const QByteArray &svg)
{
    if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        return {}; // measuring needs fonts, which need a QGuiApplication; without one there is nothing to draw on
    Node root;
    if (!parse(svg, root))
        return {};
    QList<QList<const Node *>> chains;
    QList<const Node *> path;
    moving(root, path, chains);

    QList<MotifPart> parts;
    std::set<const Node *> movingNodes;
    for (const auto &chain : chains)
        movingNodes.insert(chain.last());
    {
        QByteArray still;
        QXmlStreamWriter out(&still);
        out.writeStartDocument();
        out.writeDefaultNamespace(kSvgNs);
        writeNode(out, root, movingNodes);
        out.writeEndDocument();
        parts.append(MotifPart{.svg = still, .box = QRectF(0, 0, kWidth, kHeight), .origin = QPointF(kWidth / 2, kHeight / 2)});
    }
    for (const auto &chain : chains) {
        const QByteArray document = partDocument(root, chain);
        QSvgRenderer renderer(document);
        if (!renderer.isValid() || !renderer.elementExists(kTarget))
            continue;
        const QTransform around = renderer.transformForElement(kTarget);
        const QRectF own = renderer.boundsOnElement(kTarget);
        const QStringList classes = chain.last()->classes();
        MotifPart part{.svg = document, .animations = classes};
        if (own.isValid() && !own.isEmpty()) {
            const QRectF placed = around.mapRect(own);
            const double pad = 8 + 0.06 * std::max(placed.width(), placed.height()); // strokes and growth
            part.box = placed.adjusted(-pad, -pad, pad, pad);
            part.origin = around.map(originOf(classes, own));
        } else {
            part.box = QRectF(0, 0, kWidth, kHeight);
            part.origin = QPointF(kWidth / 2, kHeight / 2);
        }
        part.unit = std::sqrt(std::abs(around.determinant()));
        if (part.unit <= 0)
            part.unit = 1;
        parts.append(part);
    }
    return parts;
}

QImage render(const MotifPart &part, const QSize &size)
{
    if (size.isEmpty() || part.box.isEmpty() || size.width() > 8192 || size.height() > 8192)
        return {};
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QSvgRenderer renderer(part.svg);
    if (!renderer.isValid())
        return image;
    const double kx = size.width() / part.box.width(), ky = size.height() / part.box.height();
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(-part.box.x() * kx, -part.box.y() * ky);
    renderer.render(&painter, QRectF(0, 0, kWidth * kx, kHeight * ky));
    return image;
}

QStringList allowedElements() { return kElements; }
QStringList allowedAttributes() { return kAttributes; }
QStringList animationClasses() { return kClasses; }

} // namespace tempest::motif
