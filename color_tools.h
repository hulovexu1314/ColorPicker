#pragma once

#include <QColor>
#include <QRegularExpression>

inline QString hexCode(const QColor &color)
{
    return color.name().toUpper();
}

inline QString rgbCode(const QColor &color)
{
    return QStringLiteral("rgb(%1, %2, %3)").arg(color.red()).arg(color.green()).arg(color.blue());
}

inline QColor parseHex(QString text)
{
    if (text.startsWith(QLatin1Char('#'))) text.remove(0, 1);
    static const QRegularExpression digits(QStringLiteral("^(?:[0-9a-fA-F]{3}|[0-9a-fA-F]{6})$"));
    if (!digits.match(text).hasMatch()) return {};
    if (text.size() == 3) {
        QString expanded;
        for (QChar digit : text) expanded += QString(2, digit);
        text = expanded;
    }
    return QColor(QLatin1Char('#') + text);
}

inline QColor clipboardColor(const QString &text)
{
    static const QRegularExpression colors(QStringLiteral(
        R"((?<![\w#])(?:#[a-f\d]{6}\b|#[a-f\d]{3}\b|[a-f\d]{6}\b|rgba?\(\s*(\d{1,3})\s*[, ]\s*(\d{1,3})\s*[, ]\s*(\d{1,3})(?:\s*[,/]\s*(?:\d+(?:\.\d+)?|\.\d+)%?)?\s*\)))"),
        QRegularExpression::CaseInsensitiveOption);
    auto matches = colors.globalMatch(text);
    while (matches.hasNext()) {
        const auto match = matches.next();
        if (match.captured(1).isEmpty()) return parseHex(match.captured());
        const int red = match.captured(1).toInt();
        const int green = match.captured(2).toInt();
        const int blue = match.captured(3).toInt();
        if (red <= 255 && green <= 255 && blue <= 255) return QColor(red, green, blue);
    }
    return {};
}

inline bool darkColor(const QColor &color)
{
    return 299 * color.red() + 587 * color.green() + 114 * color.blue() <= 140000;
}
