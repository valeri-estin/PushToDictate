#pragma once
#include <QJsonArray>
#include <QString>
namespace ptd {
bool validRules(const QJsonArray &rules);
QString replaceWords(const QString &text, const QJsonArray &rules);
} // namespace ptd
