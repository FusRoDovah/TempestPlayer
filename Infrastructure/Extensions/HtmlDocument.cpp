#include "HtmlDocument.h"

#include "HtmlSelector.h"

#include <lexbor/dom/dom.h>
#include <lexbor/html/html.h>

namespace tempest {
namespace {

lxb_status_t append(const lxb_char_t *data, size_t length, void *target)
{
    static_cast<QByteArray *>(target)->append(reinterpret_cast<const char *>(data), qsizetype(length));
    return LXB_STATUS_OK;
}

} // namespace

HtmlNode HtmlNode::parse(const QByteArray &html)
{
    std::shared_ptr<lxb_html_document> document(lxb_html_document_create(), [](lxb_html_document *page) {
        if (page)
            lxb_html_document_destroy(page);
    });
    if (!document
        || lxb_html_document_parse(document.get(), reinterpret_cast<const lxb_char_t *>(html.constData()),
                                   size_t(html.size())) != LXB_STATUS_OK)
        return {};
    lxb_dom_node_t *node = lxb_dom_interface_node(document.get());
    return {std::move(document), node};
}

QString HtmlNode::text() const
{
    return m_node ? selector::textOf(m_node) : QString();
}

QString HtmlNode::innerHtml() const
{
    QByteArray html;
    if (m_node)
        lxb_html_serialize_deep_cb(m_node, append, &html);
    return QString::fromUtf8(html);
}

QString HtmlNode::outerHtml() const
{
    QByteArray html;
    if (m_node)
        lxb_html_serialize_tree_cb(m_node, append, &html);
    return QString::fromUtf8(html);
}

QString HtmlNode::name() const
{
    return m_node ? selector::nameOf(m_node) : QString();
}

std::optional<QString> HtmlNode::attribute(const QString &name) const
{
    return m_node ? selector::attributeOf(m_node, name) : std::nullopt;
}

HtmlNode HtmlNode::parent() const
{
    lxb_dom_node_t *node = m_node ? m_node->parent : nullptr;
    return node && node->type == LXB_DOM_NODE_TYPE_ELEMENT ? HtmlNode(m_document, node) : HtmlNode();
}

HtmlNode HtmlNode::next() const
{
    lxb_dom_node_t *node = m_node ? selector::nextElement(m_node) : nullptr;
    return node ? HtmlNode(m_document, node) : HtmlNode();
}

HtmlNode HtmlNode::previous() const
{
    lxb_dom_node_t *node = m_node ? selector::previousElement(m_node) : nullptr;
    return node ? HtmlNode(m_document, node) : HtmlNode();
}

QList<HtmlNode> HtmlNode::children() const
{
    QList<HtmlNode> result;
    for (lxb_dom_node_t *child = m_node ? m_node->first_child : nullptr; child; child = child->next) {
        if (child->type == LXB_DOM_NODE_TYPE_ELEMENT)
            result.append(HtmlNode(m_document, child));
    }
    return result;
}

QList<HtmlNode> HtmlNode::select(const QString &text, bool firstOnly) const
{
    QList<HtmlNode> result;
    const std::optional<selector::List> parsed = m_node ? selector::parse(text) : std::nullopt;
    if (!parsed)
        return result;
    // In the order of the page, without recursion: pages can be nested deeply.
    for (lxb_dom_node_t *node = m_node->first_child; node;) {
        if (node->type == LXB_DOM_NODE_TYPE_ELEMENT && selector::matches(node, *parsed, m_node)) {
            result.append(HtmlNode(m_document, node));
            if (firstOnly)
                break;
        }
        if (node->first_child) {
            node = node->first_child;
            continue;
        }
        while (node != m_node && !node->next)
            node = node->parent;
        node = node == m_node ? nullptr : node->next;
    }
    return result;
}

bool HtmlNode::isSelector(const QString &selector)
{
    return selector::parse(selector).has_value();
}

} // namespace tempest
