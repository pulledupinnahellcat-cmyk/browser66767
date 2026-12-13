#pragma once

#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>

// Small line icons drawn with QPainter. Drawing them keeps the toolbar sharp
// at every scale and avoids mismatched platform icon sets.
namespace Icons {

inline QPixmap canvas()
{
    QPixmap pixmap(40, 40);
    pixmap.setDevicePixelRatio(2.0);
    pixmap.fill(Qt::transparent);
    return pixmap;
}

inline QPen iconPen(const QColor& color = QColor(0x5f, 0x63, 0x68))
{
    QPen pen(color, 1.7);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    return pen;
}

inline QIcon back()
{
    QPixmap pixmap = canvas();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(iconPen());
    painter.drawLine(QPointF(16, 10), QPointF(8, 10));
    painter.drawLine(QPointF(8, 10), QPointF(12.2, 5.8));
    painter.drawLine(QPointF(8, 10), QPointF(12.2, 14.2));
    return QIcon(pixmap);
}

inline QIcon forward()
{
    QPixmap pixmap = canvas();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(iconPen());
    painter.drawLine(QPointF(4, 10), QPointF(12, 10));
    painter.drawLine(QPointF(12, 10), QPointF(7.8, 5.8));
    painter.drawLine(QPointF(12, 10), QPointF(7.8, 14.2));
    return QIcon(pixmap);
}

inline QIcon reload()
{
    QPixmap pixmap = canvas();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(iconPen());
    painter.drawArc(QRectF(5, 5, 10, 10), 55 * 16, 285 * 16);
    QPainterPath arrow;
    arrow.moveTo(13.1, 2.9);
    arrow.lineTo(15.4, 5.5);
    arrow.lineTo(12.2, 7.0);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(arrow);
    return QIcon(pixmap);
}

inline QIcon home()
{
    QPixmap pixmap = canvas();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(iconPen());
    QPainterPath roof;
    roof.moveTo(3.5, 10);
    roof.lineTo(10, 4);
    roof.lineTo(16.5, 10);
    painter.drawPath(roof);
    painter.drawRect(QRectF(5.7, 9.5, 8.6, 6.5));
    painter.drawLine(QPointF(10, 12), QPointF(10, 16));
    return QIcon(pixmap);
}

inline QIcon menu()
{
    QPixmap pixmap = canvas();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0x5f, 0x63, 0x68));
    painter.drawEllipse(QPointF(10, 4.8), 1.4, 1.4);
    painter.drawEllipse(QPointF(10, 10), 1.4, 1.4);
    painter.drawEllipse(QPointF(10, 15.2), 1.4, 1.4);
    return QIcon(pixmap);
}

inline QIcon star(bool filled)
{
    QPixmap pixmap = canvas();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);

    QPainterPath star;
    const QPointF center(10, 10);
    constexpr qreal outer = 7.4;
    constexpr qreal inner = 3.3;
    constexpr qreal pi = 3.14159265358979323846;
    for (int i = 0; i < 10; ++i) {
        const qreal radius = (i % 2 == 0) ? outer : inner;
        const qreal angle = -pi / 2.0 + i * pi / 5.0;
        const QPointF point(center.x() + radius * qCos(angle),
                            center.y() + radius * qSin(angle));
        if (i == 0)
            star.moveTo(point);
        else
            star.lineTo(point);
    }
    star.closeSubpath();

    if (filled) {
        painter.setPen(QPen(QColor(0xf9, 0xab, 0x00), 1.2));
        painter.setBrush(QColor(0xfb, 0xbc, 0x04));
    } else {
        painter.setPen(iconPen());
        painter.setBrush(Qt::NoBrush);
    }
    painter.drawPath(star);
    return QIcon(pixmap);
}

inline QIcon search()
{
    QPixmap pixmap = canvas();
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(iconPen(QColor(0x9a, 0xa0, 0xa6)));
    painter.drawEllipse(QPointF(9, 9), 5.3, 5.3);
    painter.drawLine(QPointF(12.9, 12.9), QPointF(16.6, 16.6));
    return QIcon(pixmap);
}

} // namespace Icons
