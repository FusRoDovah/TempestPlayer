#include "HtmlSelector.h"

#include <lexbor/dom/dom.h>

#include <algorithm>

namespace tempest::selector {
namespace {

constexpr int kDeepestNesting = 8;

bool isNameCharacter(QChar c)
{
    return c.isLetterOrNumber() || c == u'-' || c == u'_' || c.unicode() > 0x7f;
}

class Parser {
public:
    explicit Parser(const QString &text, int depth) : m_text(text), m_depth(depth) {}

    std::optional<List> list(bool relative)
    {
        List result;
        do {
            std::optional<Complex> complex = this->complex(relative);
            if (!complex)
                return std::nullopt;
            result.append(*std::move(complex));
        } while (take(u','));
        if (m_at != m_text.size())
            return std::nullopt;
        return result;
    }

private:
    QChar peek() const { return m_at < m_text.size() ? m_text.at(m_at) : QChar(); }
    bool atEnd() const { return m_at >= m_text.size(); }
    bool take(QChar c)
    {
        if (atEnd() || peek() != c)
            return false;
        ++m_at;
        return true;
    }
    bool skipSpaces()
    {
        const qsizetype start = m_at;
        while (peek().isSpace())
            ++m_at;
        return m_at > start;
    }

    QString name()
    {
        QString result;
        while (!atEnd()) {
            if (peek() == u'\\' && m_at + 1 < m_text.size())
                ++m_at;
            else if (!isNameCharacter(peek()))
                break;
            result += m_text.at(m_at++);
        }
        return result;
    }

    std::optional<Complex> complex(bool relative)
    {
        Complex result{.relative = relative, .compounds = {}};
        skipSpaces();
        QChar combinator = u' ';
        if (const QChar c = peek(); c == u'>' || c == u'+' || c == u'~') {
            combinator = c;
            result.relative = true;
            ++m_at;
            skipSpaces();
        }
        while (true) {
            Compound compound{.combinator = combinator, .tests = {}};
            if (!tests(compound.tests))
                return std::nullopt;
            result.compounds.append(compound);
            const bool space = skipSpaces();
            const QChar c = peek();
            if (atEnd() || c == u',')
                return result;
            if (c == u'>' || c == u'+' || c == u'~') {
                combinator = c;
                ++m_at;
                skipSpaces();
            } else if (space) {
                combinator = u' ';
            } else {
                return std::nullopt;
            }
        }
    }

    bool tests(QList<Simple> &result)
    {
        bool any = take(u'*');
        if (const QString element = name(); !element.isEmpty()) {
            result.append({.test = Test::Name, .name = element.toLower()});
            any = true;
        }
        while (!atEnd()) {
            Simple simple;
            if (take(u'#')) {
                simple = {.test = Test::Id, .name = name()};
            } else if (take(u'.')) {
                simple = {.test = Test::Class, .name = name()};
            } else if (take(u'[')) {
                if (!attribute(simple))
                    return false;
            } else if (take(u':')) {
                take(u':');
                if (!pseudo(simple))
                    return false;
            } else {
                break;
            }
            if (simple.name.isEmpty())
                return false;
            result.append(simple);
            any = true;
        }
        return any;
    }

    bool attribute(Simple &simple)
    {
        simple.test = Test::Attribute;
        skipSpaces();
        simple.name = name().toLower();
        skipSpaces();
        if (take(u']'))
            return true;
        if (!QStringLiteral("=~|^$*!").contains(peek()))
            return false;
        if (!take(u'=')) {
            simple.relation = peek();
            ++m_at;
            if (!take(u'='))
                return false;
        }
        simple.relation += u'=';
        skipSpaces();
        if (const QChar quote = peek(); quote == u'"' || quote == u'\'') {
            ++m_at;
            while (!atEnd() && peek() != quote) {
                if (peek() == u'\\' && m_at + 1 < m_text.size())
                    ++m_at;
                simple.value += m_text.at(m_at++);
            }
            if (!take(quote))
                return false;
        } else {
            // Sites and extensions also leave out quotes where CSS needs them.
            while (!atEnd() && peek() != u']' && !peek().isSpace())
                simple.value += m_text.at(m_at++);
        }
        if (skipSpaces() && (peek() == u'i' || peek() == u'I')) {
            simple.ignoreCase = true;
            ++m_at;
            skipSpaces();
        }
        return take(u']');
    }

    /// The text up to the bracket that closes the open one.
    std::optional<QString> argument()
    {
        const qsizetype start = m_at;
        int open = 1;
        QChar quote;
        for (; !atEnd(); ++m_at) {
            const QChar c = peek();
            if (c == u'\\') {
                ++m_at;
            } else if (!quote.isNull()) {
                if (c == quote)
                    quote = QChar();
            } else if ((c == u'"' || c == u'\'') && m_text.indexOf(c, m_at + 1) > 0) {
                quote = c;
            } else if (c == u'(') {
                ++open;
            } else if (c == u')' && --open == 0) {
                return m_text.sliced(start, m_at++ - start);
            }
        }
        return std::nullopt;
    }

    static QString unquoted(const QString &text)
    {
        const QString trimmed = text.trimmed();
        if (trimmed.size() >= 2 && (trimmed.front() == u'"' || trimmed.front() == u'\'') && trimmed.back() == trimmed.front())
            return trimmed.sliced(1, trimmed.size() - 2);
        return trimmed;
    }

    static bool readNth(const QString &text, Simple &simple)
    {
        const QString plain = text.toLower().remove(u' ');
        if (plain == u"odd" || plain == u"even") {
            simple.step = 2;
            simple.offset = plain == u"odd" ? 1 : 0;
            return true;
        }
        static const QRegularExpression nth(QStringLiteral("^(?:([+-]?\\d*)n)?([+-]?\\d+)?$"));
        const QRegularExpressionMatch match = nth.match(plain);
        if (plain.isEmpty() || !match.hasMatch())
            return false;
        if (match.hasCaptured(1)) {
            const QString step = match.captured(1);
            simple.step = step.isEmpty() || step == u"+" ? 1 : step == u"-" ? -1 : step.toInt();
        }
        simple.offset = match.captured(2).toInt();
        return true;
    }

    bool pseudo(Simple &simple)
    {
        simple.test = Test::Pseudo;
        simple.name = name();
        std::optional<QString> given;
        if (take(u'(')) {
            given = argument();
            if (!given)
                return false;
        }
        static const QStringList plain{
            QStringLiteral("first-child"), QStringLiteral("last-child"), QStringLiteral("only-child"),
            QStringLiteral("first-of-type"), QStringLiteral("last-of-type"), QStringLiteral("only-of-type"),
            QStringLiteral("empty"), QStringLiteral("root")};
        if (plain.contains(simple.name))
            return !given;
        if (!given)
            return false;
        static const QStringList nth{QStringLiteral("nth-child"), QStringLiteral("nth-last-child"),
                                     QStringLiteral("nth-of-type"), QStringLiteral("nth-last-of-type")};
        if (nth.contains(simple.name))
            return readNth(*given, simple);
        static const QStringList nested{QStringLiteral("not"), QStringLiteral("has"), QStringLiteral("is"), QStringLiteral("where")};
        if (nested.contains(simple.name)) {
            if (m_depth >= kDeepestNesting)
                return false;
            std::optional<List> list = Parser(*given, m_depth + 1).list(simple.name == u"has");
            if (!list)
                return false;
            simple.selectors = *std::move(list);
            return true;
        }
        static const QStringList byIndex{QStringLiteral("eq"), QStringLiteral("lt"), QStringLiteral("gt")};
        if (byIndex.contains(simple.name)) {
            bool ok = false;
            simple.offset = given->trimmed().toInt(&ok);
            return ok;
        }
        simple.value = unquoted(*given);
        static const QStringList patterns{QStringLiteral("matches"), QStringLiteral("matchesWholeText"),
                                          QStringLiteral("matchesWholeOwnText")};
        if (patterns.contains(simple.name)) {
            simple.pattern = QRegularExpression(simple.value, simple.name == u"matches" ? QRegularExpression::CaseInsensitiveOption
                                                                                       : QRegularExpression::NoPatternOption);
            return simple.pattern.isValid();
        }
        static const QStringList texts{QStringLiteral("contains"), QStringLiteral("containsOwn"), QStringLiteral("containsData"),
                                       QStringLiteral("containsWholeText"), QStringLiteral("containsWholeOwnText")};
        return texts.contains(simple.name);
    }

    const QString m_text;
    const int m_depth;
    qsizetype m_at = 0;
};

QString ownTextOf(lxb_dom_node *node)
{
    QString text;
    for (lxb_dom_node_t *child = node->first_child; child; child = child->next) {
        if (child->type == LXB_DOM_NODE_TYPE_TEXT)
            text += textOf(child);
    }
    return text;
}

bool isElement(const lxb_dom_node *node)
{
    return node && node->type == LXB_DOM_NODE_TYPE_ELEMENT;
}

/// Counts from 1. Only elements of the same kind count if asked for.
int positionOf(lxb_dom_node *element, bool fromEnd, bool sameType)
{
    int position = 1;
    for (lxb_dom_node *other = element; (other = fromEnd ? nextElement(other) : previousElement(other));) {
        if (!sameType || other->local_name == element->local_name)
            ++position;
    }
    return position;
}

bool matchesNth(int position, const Simple &simple)
{
    const int rest = position - simple.offset;
    return simple.step == 0 ? rest == 0 : rest % simple.step == 0 && rest / simple.step >= 0;
}

bool hasMatchFor(lxb_dom_node *element, const List &selectors)
{
    const auto below = [&](lxb_dom_node *top) {
        for (lxb_dom_node_t *node = top->first_child; node;) {
            if (isElement(node) && matches(node, selectors, element))
                return true;
            if (node->first_child) {
                node = node->first_child;
                continue;
            }
            while (node != top && !node->next)
                node = node->parent;
            node = node == top ? nullptr : node->next;
        }
        return false;
    };
    const bool besides = std::ranges::any_of(selectors, [](const Complex &complex) {
        const QChar first = complex.compounds.constFirst().combinator;
        return first == u'+' || first == u'~';
    });
    if (below(element))
        return true;
    for (lxb_dom_node *next = besides ? nextElement(element) : nullptr; next; next = nextElement(next)) {
        if (matches(next, selectors, element) || below(next))
            return true;
    }
    return false;
}

bool passesPseudo(lxb_dom_node *element, const Simple &simple, lxb_dom_node *scope)
{
    const QString &name = simple.name;
    const bool sameType = name.endsWith(u"of-type");
    if (name.startsWith(u"nth-"))
        return matchesNth(positionOf(element, name.startsWith(u"nth-last"), sameType), simple);
    if (name.startsWith(u"first-"))
        return positionOf(element, false, sameType) == 1;
    if (name.startsWith(u"last-"))
        return positionOf(element, true, sameType) == 1;
    if (name.startsWith(u"only-"))
        return positionOf(element, false, sameType) == 1 && positionOf(element, true, sameType) == 1;
    if (name == u"eq")
        return positionOf(element, false, false) - 1 == simple.offset;
    if (name == u"lt")
        return positionOf(element, false, false) - 1 < simple.offset;
    if (name == u"gt")
        return positionOf(element, false, false) - 1 > simple.offset;
    if (name == u"empty") {
        for (lxb_dom_node_t *child = element->first_child; child; child = child->next) {
            if (child->type != LXB_DOM_NODE_TYPE_COMMENT)
                return false;
        }
        return true;
    }
    if (name == u"root")
        return !isElement(element->parent);
    if (name == u"not")
        return !matches(element, simple.selectors, scope);
    if (name == u"is" || name == u"where")
        return matches(element, simple.selectors, scope);
    if (name == u"has")
        return hasMatchFor(element, simple.selectors);
    if (name == u"containsData") {
        const QString tag = nameOf(element);
        return (tag == u"script" || tag == u"style") && textOf(element).contains(simple.value, Qt::CaseInsensitive);
    }
    if (name == u"contains")
        return textOf(element).contains(simple.value, Qt::CaseInsensitive);
    if (name == u"containsOwn")
        return ownTextOf(element).contains(simple.value, Qt::CaseInsensitive);
    if (name == u"containsWholeText")
        return textOf(element).contains(simple.value);
    if (name == u"containsWholeOwnText")
        return ownTextOf(element).contains(simple.value);
    const QString text = name == u"matchesWholeOwnText" ? ownTextOf(element) : textOf(element);
    return simple.pattern.match(text).hasMatch();
}

bool passesAttribute(lxb_dom_node *element, const Simple &simple)
{
    const std::optional<QString> found = attributeOf(element, simple.name);
    if (simple.relation == u"!=")
        return found != simple.value;
    if (!found)
        return false;
    if (simple.relation.isEmpty())
        return true;
    const auto sensitivity = simple.ignoreCase ? Qt::CaseInsensitive : Qt::CaseSensitive;
    if (simple.relation == u"=")
        return found->compare(simple.value, sensitivity) == 0;
    if (simple.relation == u"|=")
        return found->compare(simple.value, sensitivity) == 0 || found->startsWith(simple.value + u'-', sensitivity);
    if (simple.value.isEmpty())
        return false;
    if (simple.relation == u"~=")
        return found->simplified().split(u' ').contains(simple.value, sensitivity);
    if (simple.relation == u"^=")
        return found->startsWith(simple.value, sensitivity);
    if (simple.relation == u"$=")
        return found->endsWith(simple.value, sensitivity);
    return found->contains(simple.value, sensitivity);
}

bool passes(lxb_dom_node *element, const Simple &simple, lxb_dom_node *scope)
{
    switch (simple.test) {
    case Test::Name:
        return nameOf(element) == simple.name;
    case Test::Id:
        return attributeOf(element, QStringLiteral("id")) == simple.name;
    case Test::Class:
        return attributeOf(element, QStringLiteral("class")).value_or(QString()).simplified().split(u' ').contains(simple.name);
    case Test::Attribute:
        return passesAttribute(element, simple);
    case Test::Pseudo:
        return passesPseudo(element, simple, scope);
    }
    return false;
}

/// Whether the element passes the compound at this index, and others the ones
/// before it.
bool matchesUpTo(lxb_dom_node *element, const Complex &complex, qsizetype index, lxb_dom_node *scope)
{
    const Compound &compound = complex.compounds.at(index);
    if (!std::ranges::all_of(compound.tests, [&](const Simple &simple) { return passes(element, simple, scope); }))
        return false;
    if (index == 0 && !complex.relative)
        return true;
    const auto leadsOn = [&](lxb_dom_node *other) {
        return index == 0 ? other == scope : isElement(other) && matchesUpTo(other, complex, index - 1, scope);
    };
    switch (compound.combinator.unicode()) {
    case u'>':
        return element->parent && leadsOn(element->parent);
    case u'+': {
        lxb_dom_node *previous = previousElement(element);
        return previous && leadsOn(previous);
    }
    case u'~':
        for (lxb_dom_node *other = previousElement(element); other; other = previousElement(other)) {
            if (leadsOn(other))
                return true;
        }
        return false;
    default:
        for (lxb_dom_node *other = element->parent; other; other = other->parent) {
            if (leadsOn(other))
                return true;
        }
        return false;
    }
}

} // namespace

std::optional<List> parse(const QString &text)
{
    return Parser(text.trimmed(), 0).list(false);
}

bool matches(lxb_dom_node *element, const List &selectors, lxb_dom_node *scope)
{
    return std::ranges::any_of(selectors, [&](const Complex &complex) {
        return matchesUpTo(element, complex, complex.compounds.size() - 1, scope);
    });
}

QString textOf(lxb_dom_node *node)
{
    size_t length = 0;
    lxb_char_t *text = lxb_dom_node_text_content(node, &length);
    if (!text)
        return {};
    const QString result = QString::fromUtf8(reinterpret_cast<const char *>(text), qsizetype(length));
    lxb_dom_document_destroy_text(node->owner_document, text);
    return result;
}

QString nameOf(lxb_dom_node *node)
{
    if (!isElement(node))
        return {};
    size_t length = 0;
    const lxb_char_t *name = lxb_dom_element_local_name(lxb_dom_interface_element(node), &length);
    return QString::fromUtf8(reinterpret_cast<const char *>(name), qsizetype(length));
}

std::optional<QString> attributeOf(lxb_dom_node *node, const QString &name)
{
    if (!isElement(node))
        return std::nullopt;
    const QByteArray key = name.toUtf8();
    lxb_dom_attr_t *attribute = lxb_dom_element_attr_by_name(
        lxb_dom_interface_element(node), reinterpret_cast<const lxb_char_t *>(key.constData()), size_t(key.size()));
    if (!attribute)
        return std::nullopt;
    size_t length = 0;
    const lxb_char_t *value = lxb_dom_attr_value(attribute, &length);
    return QString::fromUtf8(reinterpret_cast<const char *>(value), qsizetype(length));
}

lxb_dom_node *nextElement(lxb_dom_node *node)
{
    do {
        node = node->next;
    } while (node && !isElement(node));
    return node;
}

lxb_dom_node *previousElement(lxb_dom_node *node)
{
    do {
        node = node->prev;
    } while (node && !isElement(node));
    return node;
}

} // namespace tempest::selector
