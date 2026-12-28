#include <QPainter>
#include <QPainterPath>

#include "CircularCleanVisualizer.h"
#include "ThemeManager.h"

CircularCleanVisualizer::CircularCleanVisualizer(QWidget *parent)
    : QWidget(parent)
    , m_tickerText("* ОЧИСТКА МУСОРА * КЭШ ПРИЛОЖЕНИЙ * THUMBNAILS * ФОНОВЫЕ ПРОЦЕССЫ * ADB CLEANER ")
{
    setFixedSize(270, 270);
    setAttribute(Qt::WA_OpaquePaintEvent, false);

    m_animTimer = new QTimer(this);
    m_animTimer->setInterval(30); // ~33 FPS
    connect(m_animTimer, &QTimer::timeout, this, &CircularCleanVisualizer::onAnimationTick);

    reset();
}

CircularCleanVisualizer::~CircularCleanVisualizer()
{
    m_animTimer->stop();
}

void CircularCleanVisualizer::reset()
{
    m_progress = 0;
    m_tickerAngle = 0.0;
    m_particleAngle = 0.0;
    m_iconScale = 1.0;
    m_pulsePhase = 0.0;
    m_appName = "Ожидание запуска";
    m_pkgName.clear();
    m_statusText = "Готово к быстрой очистке";
    m_isRunning = false;
    m_isCompleted = false;

    // Default icon: storage clean icon from resources
    QPixmap icon(":/svg/services/storage-clean");
    if (icon.isNull())
        icon = QPixmap(":/svg/trash");
    m_appIcon = icon.scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    update();
}

void CircularCleanVisualizer::setProgress(int percent)
{
    m_progress = qBound(0, percent, 100);
    update();
}

void CircularCleanVisualizer::setCurrentApp(
    const QString &appName, const QString &pkgName, const QPixmap &icon, const QString &statusText)
{
    m_appName = appName;
    m_pkgName = pkgName;
    m_statusText = statusText;

    if (!icon.isNull())
    {
        // Round corners for the app icon
        QPixmap rounded(56, 56);
        rounded.fill(Qt::transparent);
        QPainter rp(&rounded);
        rp.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(QRectF(0, 0, 56, 56), 12, 12);
        rp.setClipPath(path);
        rp.drawPixmap(0, 0, icon.scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        rp.end();
        m_appIcon = rounded;
    }

    m_iconScale = 0.85; // trigger pulse scale
    update();
}

void CircularCleanVisualizer::setRunning(bool running)
{
    m_isRunning = running;
    m_isCompleted = false;
    if (running)
    {
        if (!m_animTimer->isActive())
            m_animTimer->start();
    }
    else
    {
        m_animTimer->stop();
    }
    update();
}

void CircularCleanVisualizer::setCompleted(bool completed, const QString &summaryText)
{
    m_isCompleted = completed;
    m_isRunning = false;
    m_progress = 100;
    m_appName = "Очистка завершена";
    m_statusText = summaryText.isEmpty() ? "Все выбранные элементы очищены" : summaryText;

    QPixmap checkPix(":/svg/check-circle");
    if (checkPix.isNull())
        checkPix = QPixmap(":/svg/check");
    if (!checkPix.isNull())
    {
        m_appIcon = checkPix.scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    m_animTimer->stop();
    update();
}

void CircularCleanVisualizer::onAnimationTick()
{
    if (m_isRunning)
    {
        // Advance circular ticker angle
        m_tickerAngle += 0.75;
        if (m_tickerAngle >= 360.0)
            m_tickerAngle -= 360.0;

        // Counter-rotating particle/accent ring
        m_particleAngle -= 1.4;
        if (m_particleAngle <= -360.0)
            m_particleAngle += 360.0;

        // Icon pulse animation
        m_pulsePhase += 0.08;
        if (m_iconScale < 1.0)
        {
            m_iconScale = qMin<qreal>(1.0, m_iconScale + 0.03);
        }

        update();
    }
}

void CircularCleanVisualizer::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
}

void CircularCleanVisualizer::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    const qreal cx = width() / 2.0;
    const qreal cy = height() / 2.0;
    const qreal outerR = qMin(width(), height()) / 2.0 - 16.0;
    const bool isDark = ThemeManager::instance()->isDark();

    const QColor trackColor = isDark ? QColor(255, 255, 255, 22) : QColor(15, 23, 42, 24);
    const QColor discBg = isDark ? QColor(20, 23, 29) : QColor(255, 255, 255);
    const QColor discBorder = isDark ? QColor(255, 255, 255, 24) : QColor(15, 23, 42, 22);
    const QColor accent = m_isCompleted ? QColor(16, 185, 129) : QColor(59, 130, 246);
    const QColor textColor = isDark ? QColor(243, 244, 246) : QColor(17, 24, 39);
    const QColor mutedColor = isDark ? QColor(156, 163, 175) : QColor(107, 114, 128);

    const qreal ringWidth = 8.0;
    const QRectF arcRect(cx - outerR, cy - outerR, outerR * 2.0, outerR * 2.0);

    // Track ring
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(trackColor, ringWidth, Qt::SolidLine, Qt::RoundCap));
    p.drawEllipse(arcRect);

    // Progress arc
    if (m_progress > 0)
    {
        p.setPen(QPen(accent, ringWidth, Qt::SolidLine, Qt::RoundCap));
        const int spanAngle = static_cast<int>(-m_progress * 3.6 * 16.0);
        p.drawArc(arcRect, 90 * 16, spanAngle);
    }
    else if (m_isRunning)
    {
        p.setPen(QPen(accent, ringWidth, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(arcRect, static_cast<int>(-m_tickerAngle * 2.0 * 16.0), -72 * 16);
    }

    // Center disc
    const qreal centerR = outerR - 22.0;
    const QRectF centerRect(cx - centerR, cy - centerR, centerR * 2.0, centerR * 2.0);
    p.setBrush(discBg);
    p.setPen(QPen(m_isCompleted ? QColor(16, 185, 129, 140) : (m_isRunning ? QColor(59, 130, 246, 120) : discBorder), 1.0));
    p.drawEllipse(centerRect);

    // App icon
    if (!m_appIcon.isNull())
    {
        p.save();
        p.translate(cx, cy - 12.0);
        qreal s = m_iconScale;
        if (m_isRunning)
            s *= (1.0 + 0.025 * std::sin(m_pulsePhase));
        p.scale(s, s);
        p.drawPixmap(-m_appIcon.width() / 2, -m_appIcon.height() / 2, m_appIcon);
        p.restore();
    }

    // Percentage
    QFont pctFont = ThemeManager::uiFont(16, QFont::Bold);
    p.setFont(pctFont);
    p.setPen(m_isCompleted ? accent : (m_isRunning ? textColor : mutedColor));
    p.drawText(QRectF(cx - 50, cy + 26, 100, 26), Qt::AlignCenter, QString::number(m_progress) + "%");
}
