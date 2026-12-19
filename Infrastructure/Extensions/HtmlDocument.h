#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <memory>
#include <optional>

struct lxb_dom_node;
struct lxb_html_document;

namespace tempest {

/// A node of a parsed page. Keeps the page alive. Everything about a null node
/// is empty.
class HtmlNode {
public:
    /// Returns the document's node.
    static HtmlNode parse(const QByteArray &html);

    HtmlNode() = default;

    bool isNull() const { return !m_node; }
    QString text() const;
    QString innerHtml() const;
    QString outerHtml() const;
    QString name() const;
    std::optional<QString> attribute(const QString &name) const;

    HtmlNode parent() const;
    HtmlNode next() const;
    HtmlNode previous() const;
    QList<HtmlNode> children() const;

    /// Finds elements below this one, in the order of the page. Understands CSS
    /// selectors and jQuery's additions, such as :contains(text) and :eq(0).
    /// Nothing is returned if the selector cannot be read.
    QList<HtmlNode> select(const QString &selector, bool firstOnly = false) const;
    static bool isSelector(const QString &selector);

private:
    HtmlNode(std::shared_ptr<lxb_html_document> document, lxb_dom_node *node)
        : m_document(std::move(document)), m_node(node)
    {
    }

    std::shared_ptr<lxb_html_document> m_document;
    lxb_dom_node *m_node = nullptr;
};

} // namespace tempest
