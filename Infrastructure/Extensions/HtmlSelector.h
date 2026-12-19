#pragma once

#include <QList>
#include <QRegularExpression>
#include <QString>

#include <optional>

struct lxb_dom_node;

/// The CSS selectors that extensions use, with the additions of jQuery.
namespace tempest::selector {

struct Complex;
using List = QList<Complex>;

enum class Test { Name, Id, Class, Attribute, Pseudo };

/// One condition, such as ".title" or ":first-child".
struct Simple {
    Test test = Test::Name;
    QString name;     ///< Of the element, class, attribute or pseudo-class.
    QString value;    ///< Of the attribute, or the text in brackets.
    QString relation; ///< Between attribute and value, such as "^=".
    bool ignoreCase = false;
    int step = 0; ///< For :nth-child(): every step-th ...
    int offset = 0; ///< ... starting here. Also the number of :eq().
    List selectors; ///< For :not(), :has() and :is().
    QRegularExpression pattern;
};

/// Conditions for one element, and how it relates to the one before.
struct Compound {
    QChar combinator = u' '; ///< ' ', '>', '+' or '~'.
    QList<Simple> tests;
};

struct Complex {
    bool relative = false; ///< Starts with a combinator, or stands in :has().
    QList<Compound> compounds;
};

/// Nothing if the selector is wrong or uses something unknown.
std::optional<List> parse(const QString &text);
/// The scope is the element that relative selectors start from.
bool matches(lxb_dom_node *element, const List &selectors, lxb_dom_node *scope);

QString textOf(lxb_dom_node *node);
QString nameOf(lxb_dom_node *node);
std::optional<QString> attributeOf(lxb_dom_node *node, const QString &name);
lxb_dom_node *nextElement(lxb_dom_node *node);
lxb_dom_node *previousElement(lxb_dom_node *node);

} // namespace tempest::selector
