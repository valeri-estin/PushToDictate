#include "rules.h"
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
namespace ptd {
bool validRules(const QJsonArray &rules) {
    if (rules.size() > 100)
        return false;
    QSet<QString> sources;
    for (const auto item : rules) {
        const auto rule = item.toObject();
        const auto source = rule.value("from").toString();
        const auto target = rule.value("to").toString();
        if (source.trimmed().isEmpty() || target.trimmed().isEmpty() || source.size() > 400 ||
            target.size() > 400 || sources.contains(source.toCaseFolded()))
            return false;
        sources.insert(source.toCaseFolded());
    }
    return true;
}
QString replaceWords(const QString &text, const QJsonArray &rules) {
    if (!validRules(rules) || rules.isEmpty())
        return text;
    // Named alternatives preserve the source rule and avoid reprocessing inserted text.
    QList<QJsonObject> ordered;
    for (const auto rule : rules)
        ordered.append(rule.toObject());
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) {
        return a.value("from").toString().size() > b.value("from").toString().size();
    });
    QStringList alternatives;
    QStringList replacements;
    for (const auto &rule : ordered) {
        const auto literal = QRegularExpression::escape(rule.value("from").toString());
        const auto expression = rule.value("caseSensitive").toBool() ? literal : "(?i:" + literal + ")";
        alternatives << "(" + expression + ")";
        replacements << rule.value("to").toString();
    }
    QRegularExpression expression("(?<![\\p{L}\\p{N}\\p{M}\\p{Pc}])(?:" + alternatives.join('|') +
                                  ")(?![\\p{L}\\p{N}\\p{M}\\p{Pc}])");
    auto matches = expression.globalMatch(text);
    QString result;
    qsizetype offset = 0;
    while (matches.hasNext()) {
        const auto match = matches.next();
        result += text.mid(offset, match.capturedStart() - offset);
        for (int i = 1; i <= replacements.size(); ++i)
            if (match.capturedStart(i) >= 0) {
                result += replacements.at(i - 1);
                break;
            }
        offset = match.capturedEnd();
    }
    return result + text.mid(offset);
}
} // namespace ptd
