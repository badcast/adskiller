#include "ProgressCircle.h"
#include "ThemeManager.h"
#include <QPainter>
#include <QPixmapCache>
#include <QtMath>
#include <QEasingCurve>
#include <QPainterPath>

ProgressCircle::ProgressCircle(QWidget *parent)
    : QWidget(parent)
    , mInfinilyMode(true)
    , mVisibleText(true)
    , mValue(0)
    , mMaximum(100)
    , mInnerRadius(0.6)
    , mOuterRadius(1.0)
    , mColor(76, 194, 255)
    , mVisibleValue(0)
    , mValueAnimation(this, "visibleValue")
    , mInfiniteAnimation(this, "infiniteAnimationValue")
    , mInfiniteAnimationValue(0.0)
{
    mValueAnimation.setEasingCurve(QEasingCurve::OutCubic);
    mInfiniteAnimation.setLoopCount(-1);
    mInfiniteAnimation.setDuration(1500);
    mInfiniteAnimation.setStartValue(0.0);
    mInfiniteAnimation.setEndValue(1.0);
    mInfiniteAnimation.start();
}

int ProgressCircle::value() const
{
    return mValue;
}

bool ProgressCircle::infinilyMode() const
{
    return mInfinilyMode;
}

int ProgressCircle::maximum() const
{
    return mMaximum;
}

qreal ProgressCircle::innerRadius() const
{
    return mInnerRadius;
}

qreal ProgressCircle::outerRadius() const
{
    return mOuterRadius;
}

QColor ProgressCircle::color() const
{
    return mColor;
}

bool ProgressCircle::getVisibleText() const
{
    return mVisibleText;
}

void ProgressCircle::setValue(int value)
{
    if (value < 0)
        value = 0;

    if (mValue != value)
    {
        mValueAnimation.stop();
        mValueAnimation.setEndValue(value);
        mValueAnimation.setDuration(400);
        mValueAnimation.start();

        mValue = value;
        emit valueChanged(value);
    }
}

void ProgressCircle::setInfinilyMode(bool value)
{
    mInfinilyMode = value;
    update();
    if (value)
    {
        mInfiniteAnimation.start();
    }
    else
    {
        mInfiniteAnimation.stop();
    }
}

void ProgressCircle::setVisibleText(bool value)
{
    if (mVisibleText != value)
    {
        mVisibleText = value;
        update();
    }
}

void ProgressCircle::setMaximum(int maximum)
{
    if (maximum < 0)
        maximum = 0;

    if (mMaximum != maximum)
    {
        mMaximum = maximum;
        update();
        emit maximumChanged(maximum);
    }
}

void ProgressCircle::setInnerRadius(qreal innerRadius)
{
    if (innerRadius > 1.0)
        innerRadius = 1.0;
    if (innerRadius < 0.0)
        innerRadius = 0.0;

    if (mInnerRadius != innerRadius)
    {
        mInnerRadius = innerRadius;
        update();
    }
}

void ProgressCircle::setOuterRadius(qreal outerRadius)
{
    if (outerRadius > 1.0)
        outerRadius = 1.0;
    if (outerRadius < 0.0)
        outerRadius = 0.0;

    if (mOuterRadius != outerRadius)
    {
        mOuterRadius = outerRadius;
        update();
    }
}

void ProgressCircle::setColor(QColor color)
{
    if (color != mColor)
    {
        mColor = color;
        update();
    }
}

static QRectF squared(QRectF rect)
{
    if (rect.width() > rect.height())
    {
        qreal diff = rect.width() - rect.height();
        return rect.adjusted(diff / 2, 0, -diff / 2, 0);
    }
    else
    {
        qreal diff = rect.height() - rect.width();
        return rect.adjusted(0, diff / 2, 0, -diff / 2);
    }
}

void ProgressCircle::paintEvent(QPaintEvent *)
{
    QPixmap pixmap;
    if (!QPixmapCache::find(key(), &pixmap))
    {
        pixmap = generatePixmap();
        QPixmapCache::insert(key(), pixmap);
    }

    QPainter painter(this);
    painter.drawPixmap(0.5 * (width() - pixmap.width()), 0.5 * (height() - pixmap.height()), pixmap);
}

void ProgressCircle::setInfiniteAnimationValue(qreal value)
{
    mInfiniteAnimationValue = value;
    update();
}

void ProgressCircle::setVisibleValue(int value)
{
    if (mVisibleValue != value)
    {
        mVisibleValue = value;
        update();
    }
}

QString ProgressCircle::key() const
{
    return QString("%1,%2,%3,%4,%5,%6,%7,%8,%9,%10")
        .arg(mInfiniteAnimationValue)
        .arg(mVisibleValue)
        .arg(mMaximum)
        .arg(mInnerRadius)
        .arg(mOuterRadius)
        .arg(width())
        .arg(height())
        .arg(mColor.rgb())
        .arg(mInfinilyMode)
        .arg(mVisibleText);
}

QPixmap ProgressCircle::generatePixmap() const
{
    QSize size = squared(rect()).size().toSize();
    if (size.width() < 10 || size.height() < 10)
        return QPixmap();

    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const qreal padding = 10.0;
    const QRectF bounds = pixmap.rect().adjusted(padding, padding, -padding, -padding);
    const qreal margin = bounds.width() * (1.0 - mOuterRadius) / 2.0;
    const QRectF circleRect = bounds.adjusted(margin, margin, -margin, -margin);

    const QPointF center = circleRect.center();
    const qreal radius = circleRect.width() / 2.0;
    if (radius <= 6.0)
        return pixmap;

    const bool isDark = ThemeManager::instance()->isDark();
    const qreal strokeWidth = qBound(4.0, radius * 0.11, 8.0);
    const QRectF arcRect(center.x() - radius, center.y() - radius, radius * 2.0, radius * 2.0);
    const QColor trackColor = isDark ? QColor(255, 255, 255, 24) : QColor(15, 23, 42, 24);
    const QColor coreColor = isDark ? QColor(20, 23, 29, 180) : QColor(248, 250, 252, 220);
    const QColor textColor = isDark ? QColor(243, 244, 246) : QColor(17, 24, 39);

    int value = qMin(mVisibleValue, mMaximum);
    qreal fillRatio = mInfinilyMode ? 0.0 : qBound(0.0, qreal(value) / qreal(mMaximum), 1.0);

    // Subtle inner surface disc
    const qreal coreR = qMax(0.0, radius - strokeWidth * 1.15);
    if (coreR > 4.0)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(coreColor);
        painter.drawEllipse(center, coreR, coreR);
    }

    // Track ring
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(trackColor, strokeWidth, Qt::SolidLine, Qt::RoundCap));
    painter.drawEllipse(arcRect);

    // Active arc
    if (mInfinilyMode)
    {
        const int startAngle = static_cast<int>((90.0 - mInfiniteAnimationValue * 360.0) * 16.0);
        painter.setPen(QPen(mColor, strokeWidth, Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(arcRect, startAngle, -90 * 16);
    }
    else if (fillRatio > 0.0)
    {
        const int spanAngle = static_cast<int>(-fillRatio * 360.0 * 16.0);
        painter.setPen(QPen(mColor, strokeWidth, Qt::SolidLine, Qt::RoundCap));
        painter.drawArc(arcRect, 90 * 16, spanAngle);
    }

    if (mVisibleText && !mInfinilyMode && coreR > 12.0)
    {
        const QString numStr = QString::number(value);
        QFont numFont = ThemeManager::uiFont(qMax(12, static_cast<int>(coreR * 0.48)), QFont::Bold);
        painter.setFont(numFont);

        QFontMetrics fm(numFont);
        QRectF textRect(center.x() - coreR, center.y() - (fm.height() / 2.0), coreR * 2.0, fm.height());

        painter.setPen(textColor);
        painter.drawText(textRect, Qt::AlignCenter, numStr);
    }

    return pixmap;
}

qreal ProgressCircle::infiniteAnimationValue() const
{
    return mInfiniteAnimationValue;
}

int ProgressCircle::visibleValue() const
{
    return mVisibleValue;
}