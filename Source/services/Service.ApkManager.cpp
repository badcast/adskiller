#include <algorithm>
#include <memory>

#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSet>
#include <QSplitter>
#include <QStringListModel>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextEdit>
#include <QVBoxLayout>

#include "ApkManagerWidget.h"
#include "Services.h"
#include "MainWindow.h"
#include "ThemeManager.h"

QIcon extractAppIcon(
    AdbShell &shell,
    const QString &apkPath,
    const QString &pkgName,
    const QString &appName,
    bool isSystem,
    QMap<QString, QIcon> &cache)
{
    if (cache.contains(pkgName))
        return cache.value(pkgName);

    QString cacheDir = QDir::tempPath() + "/adskiller_apk_icons";
    QString cacheFile = cacheDir + "/" + pkgName + ".png";
    if (QFile::exists(cacheFile))
    {
        QPixmap diskPix(cacheFile);
        if (!diskPix.isNull())
        {
            QIcon icon(diskPix);
            cache[pkgName] = icon;
            return icon;
        }
    }

    QByteArray rawData = shell.extractPackageIconData(apkPath, pkgName);
    if (!rawData.isEmpty())
    {
        QPixmap pix;
        if (pix.loadFromData(rawData))
        {
            QDir().mkpath(cacheDir);
            pix.save(cacheFile, "PNG");
            QIcon icon(pix);
            cache[pkgName] = icon;
            return icon;
        }
    }

    QIcon fallback = Generic::generateFallbackIcon(appName, pkgName, isSystem);
    cache[pkgName] = fallback;
    return fallback;
}

ApkManagerWidget::ApkManagerWidget(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
}

void ApkManagerWidget::setDevice(const AdbDevice &device)
{
    m_device = device;
    m_shell.connect(device.devId);
}

void ApkManagerWidget::setupUi()
{
    setStyleSheet(
        "QWidget { background-color: #0A0E1A; color: #F8FAFC; font-family: 'Segoe UI', 'Noto Sans', sans-serif; }"
        "QTableWidget { background-color: #0B0F19; alternate-background-color: #0F172A; color: #F8FAFC; border: 1px "
        "solid #1E293B; border-radius: 0px; gridline-color: #161F33; selection-background-color: #0284C7; "
        "selection-color: #FFFFFF; font-size: 12px; }"
        "QHeaderView::section { background-color: #0F172A; color: #94A3B8; font-weight: bold; font-size: 11px; border: "
        "none; border-bottom: 1px solid #1E293B; padding: 6px 8px; }"
        "QLineEdit { background-color: #0F172A; color: #F8FAFC; border: 1.5px solid #1E293B; border-radius: 0px; "
        "padding: 5px 10px; font-size: 12px; }"
        "QLineEdit:focus { border-color: #38BDF8; }"
        "QComboBox { background-color: #0F172A; color: #F8FAFC; border: 1.5px solid #1E293B; border-radius: 0px; "
        "padding: 5px 24px 5px 10px; font-size: 11.5px; font-weight: 500; }"
        "QComboBox:hover { border-color: #38BDF8; background-color: #131E35; }"
        "QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; border: none; width: 22px; "
        "background-color: transparent; }"
        "QComboBox::down-arrow { image: url(:/svg/arrow-down); width: 12px; height: 12px; }"
        "QComboBox::down-arrow:hover { image: url(:/svg/arrow-down-hover); }"
        "QComboBox QAbstractItemView { background-color: #0F172A; color: #F8FAFC; border: 1px solid #1E293B; "
        "selection-background-color: #0284C7; selection-color: #FFFFFF; padding: 4px; }"
        "QPushButton { background-color: #0F172A; color: #E2E8F0; border: 1.5px solid #1E293B; border-radius: 0px; "
        "padding: 5px 12px; font-size: 11.5px; font-weight: 600; }"
        "QPushButton:hover { background-color: #131E35; border-color: #38BDF8; color: #38BDF8; }"
        "QPushButton:pressed { background-color: #0B101D; border-color: #0284C7; }"
        "QPushButton:disabled { background-color: #0B101D; color: #475569; border-color: #1E293B; }"
        "QTabWidget::pane { border: 1px solid #1E293B; background-color: #0B0F19; border-radius: 0px; }"
        "QTabBar::tab { background: #0F172A; color: #94A3B8; padding: 6px 14px; font-size: 11.5px; font-weight: 600; "
        "border-radius: 0px; border-radius: 0px; margin-right: 2px; }"
        "QTabBar::tab:selected { background: #0B0F19; color: #38BDF8; border-bottom: 2px solid #38BDF8; }"
        "QTabBar::tab:hover:!selected { background: #131E35; color: #FFFFFF; }"
        "QTextEdit { background-color: #080C14; color: #E2E8F0; border: 1px solid #1E293B; border-radius: 0px; "
        "font-family: monospace; font-size: 11.5px; }"
        "QLabel { color: #94A3B8; font-size: 11.5px; }");

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 10, 14, 14);
    mainLayout->setSpacing(10);

    // Top Control Bar
    QHBoxLayout *topBar = new QHBoxLayout();
    topBar->setSpacing(8);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText("Поиск по названию приложения или packageId...");
    m_searchEdit->setClearButtonEnabled(true);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &ApkManagerWidget::onSearchOrFilterChanged);

    m_filterCombo = new QComboBox(this);
    m_filterCombo->addItem("Все приложения", "all");
    m_filterCombo->addItem("Пользовательские (3rd-party)", "user");
    m_filterCombo->addItem("Системные (System)", "system");
    m_filterCombo->addItem("Отключенные (Disabled)", "disabled");
    connect(
        m_filterCombo,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        this,
        &ApkManagerWidget::onSearchOrFilterChanged);

    QPushButton *btnRefresh = new QPushButton("Обновить", this);
    btnRefresh->setIcon(ThemeManager::icon(":/svg/refresh-cw"));
    btnRefresh->setIconSize(QSize(13, 13));
    connect(btnRefresh, &QPushButton::clicked, this, &ApkManagerWidget::loadPackages);

    QPushButton *btnInstall = new QPushButton("Установить APK", this);
    btnInstall->setIcon(ThemeManager::icon(":/svg/plus"));
    btnInstall->setIconSize(QSize(13, 13));
    btnInstall->setStyleSheet(
        "QPushButton { background-color: #0284C7; color: white; font-weight: bold; padding: 6px 14px; border: none; "
        "border-radius: 0px; }"
        "QPushButton:hover { background: #0369A1; }");
    connect(btnInstall, &QPushButton::clicked, this, &ApkManagerWidget::installApk);

    topBar->addWidget(m_searchEdit, 2);
    topBar->addWidget(m_filterCombo, 1);
    topBar->addWidget(btnRefresh);
    topBar->addWidget(btnInstall);
    mainLayout->addLayout(topBar);

    // Central Splitter: Left is Package Table, Right is Package Inspector
    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setHandleWidth(4);
    splitter->setStyleSheet("QSplitter::handle { background-color: #1E293B; border-radius: 0px; }");

    // Left Pane (Package List)
    QWidget *leftContainer = new QWidget(splitter);
    QVBoxLayout *leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(6);

    m_table = new QTableWidget(leftContainer);
    m_table->setColumnCount(5);
    m_table->setHorizontalHeaderLabels(
        QStringList() << "Иконка" << "Приложение" << "Package ID" << "Тип" << "Состояние");
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(42);
    m_table->setIconSize(QSize(28, 28));

    connect(m_table, &QTableWidget::itemSelectionChanged, this, &ApkManagerWidget::onPackageSelected);
    leftLayout->addWidget(m_table);
    splitter->addWidget(leftContainer);

    // Right Pane (Inspector)
    QWidget *rightContainer = new QWidget(splitter);
    QVBoxLayout *rightLayout = new QVBoxLayout(rightContainer);
    rightLayout->setContentsMargins(6, 0, 0, 0);
    rightLayout->setSpacing(10);

    // Top App Info Card
    QFrame *appCard = new QFrame(rightContainer);
    appCard->setStyleSheet(
        "QFrame { background-color: #0F172A; border: 1px solid #1E293B; border-radius: 0px; padding: 6px; }");
    QHBoxLayout *cardLayout = new QHBoxLayout(appCard);
    cardLayout->setContentsMargins(10, 8, 10, 8);
    cardLayout->setSpacing(14);

    m_appIconLabel = new QLabel(appCard);
    m_appIconLabel->setFixedSize(64, 64);
    m_appIconLabel->setAlignment(Qt::AlignCenter);

    QVBoxLayout *cardInfoLayout = new QVBoxLayout();
    cardInfoLayout->setSpacing(4);

    m_appNameLabel = new QLabel("Выберите приложение", appCard);
    m_appNameLabel->setStyleSheet("color: #FFFFFF; font-size: 15px; font-weight: bold; border: none;");

    QHBoxLayout *pkgRow = new QHBoxLayout();
    pkgRow->setSpacing(6);
    m_packageIdLabel = new QLabel("-", appCard);
    m_packageIdLabel->setStyleSheet("color: #38BDF8; font-size: 11.5px; font-weight: 600; border: none;");
    m_packageIdLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    QPushButton *btnCopyPkg = new QPushButton(appCard);
    btnCopyPkg->setIcon(ThemeManager::icon(":/svg/copy"));
    btnCopyPkg->setIconSize(QSize(12, 12));
    btnCopyPkg->setToolTip("Скопировать packageId");
    btnCopyPkg->setFixedSize(22, 22);
    connect(btnCopyPkg, &QPushButton::clicked, this, &ApkManagerWidget::copyPackageId);

    pkgRow->addWidget(m_packageIdLabel);
    pkgRow->addWidget(btnCopyPkg);
    pkgRow->addStretch(1);

    QHBoxLayout *badgesLayout = new QHBoxLayout();
    badgesLayout->setSpacing(6);

    m_typeBadge = new QLabel("-", appCard);
    m_typeBadge->setStyleSheet(
        "background-color: #1E293B; color: #94A3B8; border: 1px solid #334155; border-radius: 0px; padding: 2px 8px; "
        "font-size: 10.5px; font-weight: 600;");

    m_statusBadge = new QLabel("-", appCard);
    m_statusBadge->setStyleSheet(
        "background-color: #1E293B; color: #94A3B8; border: 1px solid #334155; border-radius: 0px; padding: 2px 8px; "
        "font-size: 10.5px; font-weight: 600;");

    m_installerBadge = new QLabel("-", appCard);
    m_installerBadge->setStyleSheet(
        "background-color: #1E293B; color: #94A3B8; border: 1px solid #334155; border-radius: 0px; padding: 2px 8px; "
        "font-size: 10.5px; font-weight: 600;");

    badgesLayout->addWidget(m_typeBadge);
    badgesLayout->addWidget(m_statusBadge);
    badgesLayout->addWidget(m_installerBadge);
    badgesLayout->addStretch(1);

    cardInfoLayout->addWidget(m_appNameLabel);
    cardInfoLayout->addLayout(pkgRow);
    cardInfoLayout->addLayout(badgesLayout);

    cardLayout->addWidget(m_appIconLabel);
    cardLayout->addLayout(cardInfoLayout, 1);
    rightLayout->addWidget(appCard);

    // Action Buttons Row
    QHBoxLayout *actionsLayout = new QHBoxLayout();
    actionsLayout->setSpacing(6);

    m_btnLaunch = new QPushButton("Запустить", rightContainer);
    m_btnLaunch->setIcon(ThemeManager::icon(":/svg/play"));
    m_btnLaunch->setIconSize(QSize(13, 13));
    m_btnLaunch->setStyleSheet(
        "QPushButton { background-color: #065F46; color: #34D399; border: 1px solid #059669; } QPushButton:hover { "
        "background-color: #059669; color: #FFFFFF; }");
    connect(m_btnLaunch, &QPushButton::clicked, this, &ApkManagerWidget::launchApp);

    m_btnStop = new QPushButton("Остановить", rightContainer);
    m_btnStop->setIcon(ThemeManager::icon(":/svg/close"));
    m_btnStop->setIconSize(QSize(13, 13));
    m_btnStop->setStyleSheet(
        "QPushButton { background-color: #78350F; color: #FBBF24; border: 1px solid #D97706; } QPushButton:hover { "
        "background-color: #D97706; color: #FFFFFF; }");
    connect(m_btnStop, &QPushButton::clicked, this, &ApkManagerWidget::forceStopApp);

    m_btnToggleFreeze = new QPushButton("Отключить", rightContainer);
    m_btnToggleFreeze->setIcon(ThemeManager::icon(":/svg/close"));
    m_btnToggleFreeze->setIconSize(QSize(13, 13));
    connect(m_btnToggleFreeze, &QPushButton::clicked, this, &ApkManagerWidget::toggleFreezeApp);

    m_btnClearData = new QPushButton("Сброс данных", rightContainer);
    m_btnClearData->setIcon(ThemeManager::icon(":/svg/trash"));
    m_btnClearData->setIconSize(QSize(13, 13));
    connect(m_btnClearData, &QPushButton::clicked, this, &ApkManagerWidget::clearAppData);

    m_btnExportApk = new QPushButton("Скачать APK", rightContainer);
    m_btnExportApk->setIcon(ThemeManager::icon(":/svg/download"));
    m_btnExportApk->setIconSize(QSize(13, 13));
    connect(m_btnExportApk, &QPushButton::clicked, this, &ApkManagerWidget::exportSelectedApk);

    m_btnUninstall = new QPushButton("Удалить", rightContainer);
    m_btnUninstall->setIcon(ThemeManager::icon(":/svg/trash"));
    m_btnUninstall->setIconSize(QSize(13, 13));
    m_btnUninstall->setStyleSheet(
        "QPushButton { background-color: rgba(239, 68, 68, 0.15); color: #F87171; border: 1px solid rgba(239, 68, 68, "
        "0.4); } QPushButton:hover { background-color: rgba(239, 68, 68, 0.3); color: #FFA3A3; border-color: #EF4444; "
        "}");
    connect(m_btnUninstall, &QPushButton::clicked, this, &ApkManagerWidget::uninstallApp);

    actionsLayout->addWidget(m_btnLaunch);
    actionsLayout->addWidget(m_btnStop);
    actionsLayout->addWidget(m_btnToggleFreeze);
    actionsLayout->addWidget(m_btnClearData);
    actionsLayout->addWidget(m_btnExportApk);
    actionsLayout->addWidget(m_btnUninstall);
    rightLayout->addLayout(actionsLayout);

    // Tabbed Details Inspector
    m_tabs = new QTabWidget(rightContainer);

    // Tab 1: Overview
    QWidget *tabOverview = new QWidget();
    QVBoxLayout *overLayout = new QVBoxLayout(tabOverview);
    overLayout->setContentsMargins(8, 8, 8, 8);
    m_overviewTable = new QTableWidget(tabOverview);
    m_overviewTable->setColumnCount(2);
    m_overviewTable->setHorizontalHeaderLabels(QStringList() << "Параметр" << "Значение");
    m_overviewTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_overviewTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_overviewTable->verticalHeader()->setVisible(false);
    m_overviewTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_overviewTable->setShowGrid(false);
    m_overviewTable->setAlternatingRowColors(true);
    overLayout->addWidget(m_overviewTable);
    m_tabs->addTab(tabOverview, ThemeManager::icon(":/svg/bar-chart"), "Обзор");

    // Tab 2: Permissions
    QWidget *tabPerms = new QWidget();
    QVBoxLayout *permLayout = new QVBoxLayout(tabPerms);
    permLayout->setContentsMargins(8, 8, 8, 8);
    permLayout->setSpacing(6);

    QHBoxLayout *permTop = new QHBoxLayout();
    m_permSearchEdit = new QLineEdit(tabPerms);
    m_permSearchEdit->setPlaceholderText("Поиск разрешений...");
    connect(m_permSearchEdit, &QLineEdit::textChanged, this, &ApkManagerWidget::filterPermissions);

    m_permStatLabel = new QLabel("Всего: 0", tabPerms);
    permTop->addWidget(m_permSearchEdit, 1);
    permTop->addWidget(m_permStatLabel);
    permLayout->addLayout(permTop);

    m_permTable = new QTableWidget(tabPerms);
    m_permTable->setColumnCount(3);
    m_permTable->setHorizontalHeaderLabels(QStringList() << "Категория" << "Разрешение" << "Статус");
    m_permTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_permTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_permTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_permTable->verticalHeader()->setVisible(false);
    m_permTable->setShowGrid(false);
    m_permTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    permLayout->addWidget(m_permTable);
    m_tabs->addTab(tabPerms, ThemeManager::icon(":/svg/shield"), "Разрешения");

    // Tab 3: Components
    QWidget *tabComps = new QWidget();
    QVBoxLayout *compLayout = new QVBoxLayout(tabComps);
    compLayout->setContentsMargins(8, 8, 8, 8);
    m_compTable = new QTableWidget(tabComps);
    m_compTable->setColumnCount(2);
    m_compTable->setHorizontalHeaderLabels(QStringList() << "Тип компонента" << "Имя класса / точки входа");
    m_compTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_compTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_compTable->verticalHeader()->setVisible(false);
    m_compTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    compLayout->addWidget(m_compTable);
    m_tabs->addTab(tabComps, ThemeManager::icon(":/svg/settings"), "Компоненты");

    // Tab 4: Raw Dumpsys
    QWidget *tabDump = new QWidget();
    QVBoxLayout *dumpLayout = new QVBoxLayout(tabDump);
    dumpLayout->setContentsMargins(8, 8, 8, 8);
    dumpLayout->setSpacing(6);

    QHBoxLayout *dumpTop = new QHBoxLayout();
    QLabel *dumpTitle = new QLabel("Сырые данные команды dumpsys package:", tabDump);
    QPushButton *btnCopyDump = new QPushButton("Копировать весь дамп", tabDump);
    btnCopyDump->setIcon(ThemeManager::icon(":/svg/copy"));
    btnCopyDump->setIconSize(QSize(13, 13));
    connect(btnCopyDump, &QPushButton::clicked, this, &ApkManagerWidget::copyRawDumpsys);
    dumpTop->addWidget(dumpTitle);
    dumpTop->addStretch(1);
    dumpTop->addWidget(btnCopyDump);
    dumpLayout->addLayout(dumpTop);

    m_dumpsysEdit = new QTextEdit(tabDump);
    m_dumpsysEdit->setReadOnly(true);
    dumpLayout->addWidget(m_dumpsysEdit);
    m_tabs->addTab(tabDump, ThemeManager::icon(":/svg/clipboard"), "Dumpsys");

    rightLayout->addWidget(m_tabs, 1);
    splitter->addWidget(rightContainer);

    splitter->setStretchFactor(0, 5);
    splitter->setStretchFactor(1, 6);
    mainLayout->addWidget(splitter, 1);

    // Bottom Status Bar
    QHBoxLayout *bottomBar = new QHBoxLayout();
    bottomBar->setContentsMargins(2, 0, 2, 0);

    m_statCountLabel = new QLabel("Всего: 0", this);
    m_statCountLabel->setStyleSheet("color: #94A3B8; font-size: 11px; font-weight: 500;");

    m_statusLabel = new QLabel("Готово", this);
    m_statusLabel->setStyleSheet("color: #38BDF8; font-size: 11px; font-weight: 500;");

    bottomBar->addWidget(m_statCountLabel);
    bottomBar->addStretch(1);
    bottomBar->addWidget(m_statusLabel);
    mainLayout->addLayout(bottomBar);

    updateButtonsEnabled(false);
}

void ApkManagerWidget::updateButtonsEnabled(bool enabled)
{
    m_btnLaunch->setEnabled(enabled);
    m_btnStop->setEnabled(enabled);
    m_btnToggleFreeze->setEnabled(enabled);
    m_btnClearData->setEnabled(enabled);
    m_btnExportApk->setEnabled(enabled);
    m_btnUninstall->setEnabled(enabled);
}

void ApkManagerWidget::loadPackages()
{
    if (m_device.devId.isEmpty() && MainWindow::current && !MainWindow::current->currentAdbDevice().isEmpty())
        setDevice(MainWindow::current->currentAdbDevice());

    if (!m_shell.isConnect() && !m_device.devId.isEmpty())
        m_shell.connect(m_device.devId);

    if (!m_shell.isConnect())
    {
        m_statusLabel->setText("Нет подключения к устройству");
        return;
    }

    m_statusLabel->setText("Загрузка списка пакетов устройства...");
    qApp->processEvents();

    auto packages = m_shell.getPackageList();
    if (packages.isEmpty() && !m_shell.isConnect())
    {
        m_statusLabel->setText("[X] Ошибка при получении списка пакетов");
        return;
    }

    m_allPackages.clear();
    for (const auto &p : packages)
    {
        AppPackageInfo info;
        static_cast<AdbPackageInfo &>(info) = p;
        info.icon = Generic::generateFallbackIcon(info.appName, info.packageName, info.isSystem);
        m_allPackages.append(info);
    }

    populateTable();

    int userCount = 0, sysCount = 0, disCount = 0;
    for (const auto &p : m_allPackages)
    {
        if (p.isSystem)
            sysCount++;
        else
            userCount++;
        if (p.isDisabled)
            disCount++;
    }

    m_statCountLabel->setText(QString("Всего: %1 | Пользовательских: %2 | Системных: %3 | Отключенных: %4")
                                  .arg(m_allPackages.size())
                                  .arg(userCount)
                                  .arg(sysCount)
                                  .arg(disCount));
    m_statusLabel->setText("Готово");
}

void ApkManagerWidget::populateTable()
{
    m_table->setRowCount(0);

    QString filterText = m_searchEdit->text().trimmed().toLower();
    QString filterType = m_filterCombo->currentData().toString();

    int row = 0;
    for (int i = 0; i < m_allPackages.size(); ++i)
    {
        const AppPackageInfo &info = m_allPackages[i];

        if (filterType == "user" && info.isSystem)
            continue;
        if (filterType == "system" && !info.isSystem)
            continue;
        if (filterType == "disabled" && !info.isDisabled)
            continue;

        if (!filterText.isEmpty())
        {
            if (!info.packageName.toLower().contains(filterText) && !info.appName.toLower().contains(filterText))
                continue;
        }

        m_table->insertRow(row);

        QTableWidgetItem *iconItem = new QTableWidgetItem();
        iconItem->setIcon(info.icon);
        iconItem->setData(Qt::UserRole, i);

        QTableWidgetItem *nameItem = new QTableWidgetItem(info.appName);
        nameItem->setData(Qt::UserRole, i);

        QTableWidgetItem *pkgItem = new QTableWidgetItem(info.packageName);
        pkgItem->setData(Qt::UserRole, i);

        QTableWidgetItem *typeItem = new QTableWidgetItem(
            QIcon(info.isSystem ? ":/svg/settings" : ":/svg/users"), info.isSystem ? "Системное" : "Пользовательское");
        typeItem->setForeground(info.isSystem ? QColor("#94A3B8") : QColor("#34D399"));

        QTableWidgetItem *statusItem = new QTableWidgetItem(
            QIcon(info.isDisabled ? ":/svg/close" : ":/svg/check"), info.isDisabled ? "Отключено" : "Активно");
        statusItem->setForeground(info.isDisabled ? QColor("#EF4444") : QColor("#10B981"));

        m_table->setItem(row, 0, iconItem);
        m_table->setItem(row, 1, nameItem);
        m_table->setItem(row, 2, pkgItem);
        m_table->setItem(row, 3, typeItem);
        m_table->setItem(row, 4, statusItem);

        row++;
    }

    if (m_table->rowCount() > 0)
    {
        m_table->selectRow(0);
    }
    else
    {
        clearInspector();
    }
}

void ApkManagerWidget::onSearchOrFilterChanged()
{
    populateTable();
}

void ApkManagerWidget::clearInspector()
{
    m_appIconLabel->clear();
    m_appNameLabel->setText("Приложение не выбрано");
    m_packageIdLabel->setText("-");
    m_typeBadge->setText("-");
    m_statusBadge->setText("-");
    m_installerBadge->setText("-");
    m_overviewTable->setRowCount(0);
    m_permTable->setRowCount(0);
    m_compTable->setRowCount(0);
    m_dumpsysEdit->clear();
    updateButtonsEnabled(false);
}

void ApkManagerWidget::onPackageSelected()
{
    int curRow = m_table->currentRow();
    if (curRow < 0)
    {
        clearInspector();
        return;
    }

    QTableWidgetItem *item = m_table->item(curRow, 0);
    if (!item)
        return;

    int pkgIndex = item->data(Qt::UserRole).toInt();
    if (pkgIndex < 0 || pkgIndex >= m_allPackages.size())
        return;

    AppPackageInfo &pkgInfo = m_allPackages[pkgIndex];
    inspectPackage(pkgInfo, curRow);
}

void ApkManagerWidget::inspectPackage(AppPackageInfo &pkgInfo, int tableRow)
{
    m_statusLabel->setText("Получение подробных данных для " + pkgInfo.packageName + "...");
    qApp->processEvents();

    QIcon extracted
        = extractAppIcon(m_shell, pkgInfo.apkPath, pkgInfo.packageName, pkgInfo.appName, pkgInfo.isSystem, m_iconCache);
    pkgInfo.icon = extracted;

    QTableWidgetItem *iconItem = m_table->item(tableRow, 0);
    if (iconItem)
        iconItem->setIcon(extracted);

    m_appIconLabel->setPixmap(extracted.pixmap(64, 64));
    m_appNameLabel->setText(pkgInfo.appName);
    m_packageIdLabel->setText(pkgInfo.packageName);

    if (pkgInfo.isSystem)
    {
        m_typeBadge->setText("Системное");
        m_typeBadge->setStyleSheet(
            "background-color: #1E293B; color: #94A3B8; border: 1px solid #334155; border-radius: 0px; padding: 2px "
            "8px; font-size: 10.5px; font-weight: 600;");
    }
    else
    {
        m_typeBadge->setText("Пользовательское");
        m_typeBadge->setStyleSheet(
            "background-color: #064E3B; color: #34D399; border: 1px solid #059669; border-radius: 0px; padding: 2px "
            "8px; font-size: 10.5px; font-weight: 600;");
    }

    if (pkgInfo.isDisabled)
    {
        m_statusBadge->setText("Отключено");
        m_statusBadge->setStyleSheet(
            "background-color: #450A0A; color: #F87171; border: 1px solid #DC2626; border-radius: 0px; padding: 2px "
            "8px; font-size: 10.5px; font-weight: 600;");
        m_btnToggleFreeze->setText("Включить");
        m_btnToggleFreeze->setIcon(ThemeManager::icon(":/svg/play"));
        m_btnToggleFreeze->setStyleSheet(
            "QPushButton { background-color: #065F46; color: #34D399; border: 1px solid #059669; } QPushButton:hover { "
            "background-color: #059669; color: #FFFFFF; }");
    }
    else
    {
        m_statusBadge->setText("Активно");
        m_statusBadge->setStyleSheet(
            "background-color: #064E3B; color: #34D399; border: 1px solid #059669; border-radius: 0px; padding: 2px "
            "8px; font-size: 10.5px; font-weight: 600;");
        m_btnToggleFreeze->setText("Отключить");
        m_btnToggleFreeze->setIcon(ThemeManager::icon(":/svg/close"));
        m_btnToggleFreeze->setStyleSheet(
            "QPushButton { background-color: #0F172A; color: #E2E8F0; border: 1.5px solid #1E293B; border-radius: 0px; "
            "} QPushButton:hover { background-color: #131E35; border-color: #38BDF8; color: #38BDF8; }");
    }

    auto details = m_shell.getPackageDetails(pkgInfo.packageName);
    m_currentDetails = AppDetails();
    static_cast<AdbPackageDetails &>(m_currentDetails) = details;
    m_currentDetails.appName = pkgInfo.appName;
    m_currentDetails.icon = extracted;
    m_currentDetails.isSystem = pkgInfo.isSystem;
    m_currentDetails.isDisabled = pkgInfo.isDisabled;

    if (m_currentDetails.codePath.isEmpty() || m_currentDetails.codePath == "-")
        m_currentDetails.codePath = pkgInfo.apkPath;

    QString instText = m_currentDetails.installer;
    if (instText == "com.android.vending")
        instText = "Google Play Store";
    else if (instText.contains("packageinstaller"))
        instText = "Пакетный установщик";
    else if (instText.isEmpty() || instText == "-")
        instText = "Прямая установка / ADB";

    m_installerBadge->setText(instText);

    fillOverviewTab(m_currentDetails);
    fillPermissionsTab(m_currentDetails);
    fillComponentsTab(m_currentDetails);
    m_dumpsysEdit->setPlainText(m_currentDetails.rawDumpsys);

    updateButtonsEnabled(true);
    m_statusLabel->setText("Готово");
}

void ApkManagerWidget::fillOverviewTab(const AppDetails &d)
{
    m_overviewTable->setRowCount(0);

    auto addRow = [this](const QString &param, const QString &val) {
        int r = m_overviewTable->rowCount();
        m_overviewTable->insertRow(r);

        QTableWidgetItem *pItem = new QTableWidgetItem(param);
        pItem->setForeground(QColor("#94A3B8"));
        pItem->setFont(ThemeManager::uiFont(9, QFont::Bold));

        QTableWidgetItem *vItem = new QTableWidgetItem(val);
        vItem->setForeground(QColor("#FFFFFF"));

        m_overviewTable->setItem(r, 0, pItem);
        m_overviewTable->setItem(r, 1, vItem);
    };

    addRow("Название приложения", d.appName);
    addRow("Идентификатор пакета (Package ID)", d.packageName);
    addRow("Версия (versionName)", d.versionName);
    addRow("Номер сборки (versionCode)", d.versionCode);
    addRow(
        "Целевая версия ОС (targetSdk)", d.targetSdk + " (" + AdbShell::sdkToAndroidVersion(d.targetSdk.toInt()) + ")");
    addRow("Минимальная версия ОС (minSdk)", d.minSdk + " (" + AdbShell::sdkToAndroidVersion(d.minSdk.toInt()) + ")");
    addRow("Размер файла APK", d.apkSize > 0 ? Generic::formatSizes(d.apkSize) : "-");
    addRow("Путь к APK на устройстве", d.codePath);
    addRow("Каталог данных (dataDir)", d.dataDir);
    addRow("Архитектура CPU (primaryCpuAbi)", d.primaryCpuAbi);
    addRow("Источник / Установщик", d.installer);
    addRow("Дата первой установки", d.firstInstallTime);
    addRow("Дата последнего обновления", d.lastUpdateTime);
    addRow("Главная активность (Main Activity)", d.mainActivity);
    addRow("Цифровая подпись / Сертификат", d.signatures.left(120) + (d.signatures.size() > 120 ? "..." : ""));
}

void ApkManagerWidget::fillPermissionsTab(const AppDetails &d)
{
    m_permTable->setRowCount(0);
    int grantedCount = 0;

    for (const QString &perm : d.requestedPermissions)
    {
        int r = m_permTable->rowCount();
        m_permTable->insertRow(r);

        QString cat = "Системное";
        QString catIcon = ":/svg/settings";
        if (perm.contains("CAMERA"))
        {
            cat = "Камера";
            catIcon = ":/svg/eye";
        }
        else if (perm.contains("LOCATION"))
        {
            cat = "Геолокация";
            catIcon = ":/svg/globe";
        }
        else if (perm.contains("AUDIO") || perm.contains("RECORD"))
        {
            cat = "Микрофон";
            catIcon = ":/svg/volume";
        }
        else if (perm.contains("STORAGE") || perm.contains("MEDIA"))
        {
            cat = "Память и файлы";
            catIcon = ":/svg/folder";
        }
        else if (perm.contains("CONTACTS"))
        {
            cat = "Контакты";
            catIcon = ":/svg/users";
        }
        else if (perm.contains("SMS") || perm.contains("PHONE") || perm.contains("CALL"))
        {
            cat = "Связь и SMS";
            catIcon = ":/svg/message-circle";
        }
        else if (perm.contains("INTERNET") || perm.contains("NETWORK"))
        {
            cat = "Интернет";
            catIcon = ":/svg/wifi";
        }
        else if (perm.contains("BLUETOOTH"))
        {
            cat = "Bluetooth";
            catIcon = ":/svg/wifi";
        }
        else if (perm.contains("NOTIFICATION"))
        {
            cat = "Уведомления";
            catIcon = ":/svg/lightbulb";
        }

        bool granted = d.grantedPermissions.contains(perm);
        if (granted)
            grantedCount++;

        QTableWidgetItem *catItem = new QTableWidgetItem(QIcon(catIcon), cat);
        QTableWidgetItem *permItem = new QTableWidgetItem(perm);
        QTableWidgetItem *statusItem
            = new QTableWidgetItem(QIcon(granted ? ":/svg/check" : ":/svg/close"), granted ? "Разрешено" : "Запрещено");
        statusItem->setForeground(granted ? QColor("#34D399") : QColor("#F87171"));

        m_permTable->setItem(r, 0, catItem);
        m_permTable->setItem(r, 1, permItem);
        m_permTable->setItem(r, 2, statusItem);
    }

    m_permStatLabel->setText(QString("Всего: %1 | Разрешено: %2 | Запрещено: %3")
                                 .arg(d.requestedPermissions.size())
                                 .arg(grantedCount)
                                 .arg(d.requestedPermissions.size() - grantedCount));
}

void ApkManagerWidget::filterPermissions(const QString &text)
{
    QString search = text.trimmed().toLower();
    for (int r = 0; r < m_permTable->rowCount(); ++r)
    {
        bool match = false;
        if (search.isEmpty())
        {
            match = true;
        }
        else
        {
            for (int c = 0; c < m_permTable->columnCount(); ++c)
            {
                QTableWidgetItem *it = m_permTable->item(r, c);
                if (it && it->text().toLower().contains(search))
                {
                    match = true;
                    break;
                }
            }
        }
        m_permTable->setRowHidden(r, !match);
    }
}

void ApkManagerWidget::fillComponentsTab(const AppDetails &d)
{
    m_compTable->setRowCount(0);

    auto addComp = [this](const QString &type, const QString &name, const QString &iconPath) {
        int r = m_compTable->rowCount();
        m_compTable->insertRow(r);
        QTableWidgetItem *tItem = new QTableWidgetItem(ThemeManager::icon(iconPath), type);
        tItem->setForeground(QColor("#38BDF8"));
        QTableWidgetItem *nItem = new QTableWidgetItem(name);
        nItem->setForeground(QColor("#FFFFFF"));
        m_compTable->setItem(r, 0, tItem);
        m_compTable->setItem(r, 1, nItem);
    };

    for (const QString &act : d.activities)
        addComp("Активность (Activity)", act, ":/svg/play");
    for (const QString &srv : d.services)
        addComp("Служба (Service)", srv, ":/svg/settings");
    for (const QString &rec : d.receivers)
        addComp("Приемник (Receiver)", rec, ":/svg/wifi");
    for (const QString &prv : d.providers)
        addComp("Провайдер (Provider)", prv, ":/svg/folder");
}

void ApkManagerWidget::launchApp()
{
    if (m_currentDetails.packageName.isEmpty())
        return;

    m_statusLabel->setText("Запуск " + m_currentDetails.packageName + "...");
    qApp->processEvents();

    if (m_shell.launchPackage(m_currentDetails.packageName))
        m_statusLabel->setText("[+] Приложение запущено: " + m_currentDetails.packageName);
    else
        m_statusLabel->setText("Не удалось запустить приложение");
}

void ApkManagerWidget::forceStopApp()
{
    if (m_currentDetails.packageName.isEmpty())
        return;

    m_statusLabel->setText("Остановка " + m_currentDetails.packageName + "...");
    qApp->processEvents();

    if (m_shell.stopPackage(m_currentDetails.packageName))
        m_statusLabel->setText("Приложение остановлено: " + m_currentDetails.packageName);
    else
        m_statusLabel->setText("Ошибка при остановке приложения");
}

void ApkManagerWidget::toggleFreezeApp()
{
    if (m_currentDetails.packageName.isEmpty())
        return;

    bool wasDisabled = m_currentDetails.isDisabled;

    m_statusLabel->setText((wasDisabled ? "Включение " : "Отключение ") + m_currentDetails.packageName + "...");
    qApp->processEvents();

    if (m_shell.setPackageEnabled(m_currentDetails.packageName, wasDisabled))
    {
        m_currentDetails.isDisabled = !wasDisabled;

        int curRow = m_table->currentRow();
        if (curRow >= 0)
        {
            QTableWidgetItem *item = m_table->item(curRow, 0);
            if (item)
            {
                int idx = item->data(Qt::UserRole).toInt();
                if (idx >= 0 && idx < m_allPackages.size())
                    m_allPackages[idx].isDisabled = m_currentDetails.isDisabled;
            }

            QTableWidgetItem *statusItem = m_table->item(curRow, 4);
            if (statusItem)
            {
                statusItem->setText(m_currentDetails.isDisabled ? "Отключено" : "Активно");
                statusItem->setIcon(QIcon(m_currentDetails.isDisabled ? ":/svg/close" : ":/svg/check"));
                statusItem->setForeground(m_currentDetails.isDisabled ? QColor("#EF4444") : QColor("#10B981"));
            }
        }

        if (m_currentDetails.isDisabled)
        {
            m_statusBadge->setText("Отключено");
            m_statusBadge->setStyleSheet(
                "background-color: #450A0A; color: #F87171; border: 1px solid #DC2626; border-radius: 0px; padding: "
                "2px 8px; font-size: 10.5px; font-weight: 600;");
            m_btnToggleFreeze->setText("Включить");
            m_btnToggleFreeze->setIcon(ThemeManager::icon(":/svg/play"));
            m_btnToggleFreeze->setStyleSheet(
                "QPushButton { background-color: #065F46; color: #34D399; border: 1px solid #059669; } "
                "QPushButton:hover { background-color: #059669; color: #FFFFFF; }");
        }
        else
        {
            m_statusBadge->setText("Активно");
            m_statusBadge->setStyleSheet(
                "background-color: #064E3B; color: #34D399; border: 1px solid #059669; border-radius: 0px; padding: "
                "2px 8px; font-size: 10.5px; font-weight: 600;");
            m_btnToggleFreeze->setText("Отключить");
            m_btnToggleFreeze->setIcon(ThemeManager::icon(":/svg/close"));
            m_btnToggleFreeze->setStyleSheet(
                "QPushButton { background-color: #0F172A; color: #E2E8F0; border: 1.5px solid #1E293B; border-radius: "
                "0px; } QPushButton:hover { background-color: #131E35; border-color: #38BDF8; color: #38BDF8; }");
        }

        m_statusLabel->setText(wasDisabled ? "[+] Приложение включено" : "Приложение отключено");
    }
    else
    {
        m_statusLabel->setText("[x] Ошибка смены состояния приложения");
    }
}

void ApkManagerWidget::clearAppData()
{
    if (m_currentDetails.packageName.isEmpty())
        return;

    auto ans = QMessageBox::question(
        this,
        "Очистка данных",
        "Вы действительно хотите сбросить все данные и кэш приложения " + m_currentDetails.appName + " ("
            + m_currentDetails.packageName + ")?",
        QMessageBox::Yes | QMessageBox::No);

    if (ans != QMessageBox::Yes)
        return;

    m_statusLabel->setText("Очистка данных " + m_currentDetails.packageName + "...");
    qApp->processEvents();

    if (m_shell.clearPackageData(m_currentDetails.packageName))
        m_statusLabel->setText("[+] Данные приложения успешно сброшены");
    else
        m_statusLabel->setText("[x] Не удалось очистить данные");
}

void ApkManagerWidget::exportSelectedApk()
{
    if (m_currentDetails.packageName.isEmpty() || m_currentDetails.codePath.isEmpty())
        return;

    QString defName = QDir::homePath() + "/" + m_currentDetails.packageName + ".apk";
    QString savePath = QFileDialog::getSaveFileName(this, "Сохранить APK файл", defName, "Android Package (*.apk)");
    if (savePath.isEmpty())
        return;

    m_statusLabel->setText("Выгрузка APK файла с устройства...");
    qApp->processEvents();

    if (m_shell.pullFile(m_currentDetails.codePath, savePath))
    {
        m_statusLabel->setText("[+] APK успешно сохранен: " + savePath);
        QMessageBox::information(this, "Успешно", "APK файл успешно выгружен на компьютер:\n" + savePath);
    }
    else
    {
        m_statusLabel->setText("[x] Ошибка при скачивании APK");
        QMessageBox::warning(this, "Ошибка", "Не удалось скачать APK файл с устройства.");
    }
}

void ApkManagerWidget::installApk()
{
    QString apkFile = QFileDialog::getOpenFileName(
        this, "Выберите APK файл для установки", QDir::homePath(), "Android Package (*.apk)");
    if (apkFile.isEmpty())
        return;

    m_statusLabel->setText("Установка APK на устройство...");
    qApp->processEvents();

    auto [ok, output] = m_shell.installPackage(apkFile, true);

    if (ok)
    {
        m_statusLabel->setText("[+] Приложение успешно установлено!");
        QMessageBox::information(this, "Установка завершена", "Приложение успешно установлено на устройство.");
        loadPackages();
    }
    else
    {
        m_statusLabel->setText("[x] Ошибка установки APK");
        QMessageBox::warning(this, "Ошибка установки", "Не удалось установить APK:\n" + output);
    }
}

void ApkManagerWidget::uninstallApp()
{
    if (m_currentDetails.packageName.isEmpty())
        return;

    auto ans = QMessageBox::question(
        this,
        "Удаление приложения",
        "Вы действительно хотите удалить " + m_currentDetails.appName + "\n(" + m_currentDetails.packageName
            + ") с устройства?",
        QMessageBox::Yes | QMessageBox::No);

    if (ans != QMessageBox::Yes)
        return;

    m_statusLabel->setText("Удаление " + m_currentDetails.packageName + "...");
    qApp->processEvents();

    if (m_shell.uninstallPackage(m_currentDetails.packageName))
    {
        m_statusLabel->setText("[+] Приложение удалено: " + m_currentDetails.packageName);
        QMessageBox::information(this, "Удалено", "Приложение успешно удалено.");
        loadPackages();
    }
    else
    {
        m_statusLabel->setText("[x] Не удалось удалить приложение");
        QMessageBox::warning(this, "Ошибка", "Не удалось удалить приложение.");
    }
}

void ApkManagerWidget::copyPackageId()
{
    if (!m_currentDetails.packageName.isEmpty())
    {
        QApplication::clipboard()->setText(m_currentDetails.packageName);
        m_statusLabel->setText("Package ID скопирован в буфер обмена");
    }
}

void ApkManagerWidget::copyRawDumpsys()
{
    if (!m_dumpsysEdit->toPlainText().isEmpty())
    {
        QApplication::clipboard()->setText(m_dumpsysEdit->toPlainText());
        m_statusLabel->setText("Дамп скопирован в буфер обмена");
    }
}

void ApkManagerWidget::resetSession()
{
    if (m_shell.isConnect())
        m_shell.disconnect();
    m_device = AdbDevice {};
    m_allPackages.clear();
    m_iconCache.clear();
    m_currentDetails = AppDetails();

    if (m_table)
    {
        m_table->blockSignals(true);
        m_table->setRowCount(0);
        m_table->blockSignals(false);
    }

    if (m_searchEdit)
        m_searchEdit->clear();

    clearInspector();

    if (m_statusLabel)
        m_statusLabel->setText(QString::fromUtf8("Готов"));
    if (m_statCountLabel)
        m_statCountLabel->setText(QString::fromUtf8("Приложений: 0"));
}

ApkManagerService::ApkManagerService(QObject *parent)
    : Service(DeviceConnectType::ADB, parent)
{
    title = "APK Менеджер";
}

ApkManagerService::~ApkManagerService()
{
    stop();
}

QString ApkManagerService::uuid() const
{
    return IDServiceAPKManagerString;
}

QString ApkManagerService::getInternalData()
{
    QStringList data {"Device = " + mAdbDevice.devId};
    auto *widget = MainWindow::current
                       ? static_cast<ApkManagerWidget *>(MainWindow::current->pageWidget(ApkManagerPage))
                       : nullptr;
    if (widget)
    {
        data << "Search = " + widget->m_searchEdit->text() << "Filter = " + widget->m_filterCombo->currentText();
        QStringList packages;
        for (int row = 0; row < widget->m_table->rowCount(); ++row)
        {
            if (auto *item = widget->m_table->item(row, 2))
                packages << item->text();
        }
        data << "Packages = " + packages.join('\t');
    }
    return Service::getInternalData() + ":" + data.join('\t');
}

PageIndex ApkManagerService::targetPage()
{
    return ApkManagerPage;
}

QString ApkManagerService::widgetIconName()
{
    return "apk-manager";
}

bool ApkManagerService::canStart()
{
    return Service::canStart();
}

bool ApkManagerService::isStarted()
{
    return m_started;
}

bool ApkManagerService::isFinish()
{
    return m_finished;
}

bool ApkManagerService::start()
{
    sendCheckPull();
    if (!canStart())
        return false;

    m_started = true;
    m_finished = false;

    if (MainWindow::current)
    {
        auto *widget = static_cast<ApkManagerWidget *>(MainWindow::current->pageWidget(ApkManagerPage));
        if (widget)
        {
            widget->resetSession();
            widget->setDevice(mAdbDevice);
            widget->loadPackages();
        }
    }

    return true;
}

void ApkManagerService::stop()
{
    m_started = false;
    m_finished = true;

    if (MainWindow::current)
    {
        auto *widget = static_cast<ApkManagerWidget *>(MainWindow::current->pageWidget(ApkManagerPage));
        if (widget)
            widget->resetSession();
    }
}
