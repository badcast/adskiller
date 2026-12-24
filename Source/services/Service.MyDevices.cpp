#include <QBrush>
#include <QCheckBox>
#include <QColor>
#include <QFont>
#include <QHeaderView>
#include <QIcon>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QStandardItemModel>

#include "Services.h"
#include "MainWindow.h"
#include "ThemeManager.h"

static QIcon createBrandBadgeIcon(const QString &vendorRaw)
{
    QString vendor = vendorRaw.trimmed().toLower();
    QString letter = "D";
    QColor bgTop, bgBot;
    QColor textColor = Qt::white;

    if (vendor.contains("xiaomi") || vendor.contains("redmi") || vendor.contains("poco") || vendor.contains("mi"))
    {
        letter = "X";
        bgTop = ThemeManager::autoColor(QColor("#FF4D4D"));
        bgBot = ThemeManager::autoColor(QColor("#D32F2F")); // Red background for Xiaomi as requested
    }
    else if (vendor.contains("samsung"))
    {
        letter = "S";
        bgTop = ThemeManager::autoColor(QColor("#1E88E5"));
        bgBot = ThemeManager::autoColor(QColor("#0D47A1"));
    }
    else if (vendor.contains("huawei") || vendor.contains("honor"))
    {
        letter = "H";
        bgTop = ThemeManager::autoColor(QColor("#EF5350"));
        bgBot = ThemeManager::autoColor(QColor("#B71C1C"));
    }
    else if (vendor.contains("oneplus"))
    {
        letter = "1+";
        bgTop = ThemeManager::autoColor(QColor("#E53935"));
        bgBot = ThemeManager::autoColor(QColor("#B71C1C"));
    }
    else if (vendor.contains("oppo") || vendor.contains("realme"))
    {
        letter = vendor.contains("realme") ? "R" : "O";
        bgTop = ThemeManager::autoColor(QColor("#43A047"));
        bgBot = ThemeManager::autoColor(QColor("#1B5E20"));
    }
    else if (vendor.contains("vivo") || vendor.contains("iqoo"))
    {
        letter = "V";
        bgTop = ThemeManager::autoColor(QColor("#00ACC1"));
        bgBot = ThemeManager::autoColor(QColor("#006064"));
    }
    else if (vendor.contains("google") || vendor.contains("pixel"))
    {
        letter = "G";
        bgTop = ThemeManager::autoColor(QColor("#4285F4"));
        bgBot = ThemeManager::autoColor(QColor("#1A73E8"));
    }
    else if (vendor.contains("apple"))
    {
        letter = "A";
        bgTop = ThemeManager::autoColor(QColor("#757575"));
        bgBot = ThemeManager::autoColor(QColor("#303030"));
    }
    else
    {
        letter = vendorRaw.isEmpty() ? "D" : vendorRaw.left(1).toUpper();
        bgTop = ThemeManager::autoColor(QColor("#0078D4"));
        bgBot = ThemeManager::autoColor(QColor("#004E8C"));
    }

    constexpr int size = 26;
    QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter p;
    if (p.begin(&img))
    {
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);

        // Draw rounded badge rectangle
        QPainterPath path;
        path.addRoundedRect(QRectF(1, 1, size - 2, size - 2), 6, 6);

        QLinearGradient grad(0, 0, 0, size);
        grad.setColorAt(0.0, bgTop);
        grad.setColorAt(1.0, bgBot);
        p.fillPath(path, grad);

        p.setPen(QPen(ThemeManager::autoColor(QColor(255, 255, 255, 70)), 1));
        p.drawPath(path);

        // Draw text letter
        p.setPen(textColor);
        QFont f = p.font();
        f.setBold(true);
        f.setPixelSize(letter.length() > 1 ? 10 : 13);
        p.setFont(f);
        p.drawText(QRectF(0, 0, size, size), Qt::AlignCenter, letter);

        p.end();
    }
    return QIcon(QPixmap::fromImage(img));
}

QString MyDeviceService::uuid() const
{
    return IDServiceMyDeviceString;
}

QString MyDeviceService::getInternalData()
{
    QStringList data {"Request pending = " + QString((mInternalData & 2) ? "yes" : "no")};
    if (dateEditBegin && dateEditEnd)
        data << "Date range = " + dateEditBegin->date().toString(Qt::ISODate) + " to "
                    + dateEditEnd->date().toString(Qt::ISODate);
    if (guaranteeFilter)
        data << "Guarantee filter = " + QString(guaranteeFilter->isChecked() ? "on" : "off");
    data << "Active devices = " + QString::number(actual ? actual->size() : 0)
         << "Expired devices = " + QString::number(expired ? expired->size() : 0);
    return Service::getInternalData() + ":" + data.join('\t');
}

QString MyDeviceService::widgetIconName()
{
    return "my-devices";
}

PageIndex MyDeviceService::targetPage()
{
    return PageIndex::MyDevicesPage;
}

void MyDeviceService::slotRefresh()
{
    if (!isStarted() || (mInternalData & 0x2))
        return;
    clearMyDevicesPage("Запрос...");
    mInternalData |= 0x2;
    QDateTime dtStart = dateEditBegin->dateTime();
    QDateTime dtEnd = dateEditEnd->dateTime();
    if (actual)
        actual->clear();
    if (expired)
        expired->clear();
    guaranteeFilter->setEnabled(false);
    refreshButton->setEnabled(false);

    QJsonObject request;
    request["rangeStart"] = dtStart.toString(Qt::ISODate);
    request["rangeEnd"] = dtEnd.toString(Qt::ISODate);
    request["showFlag"] = 0x3;

    Network &session = MainWindow::current->network;
    if (!session.isAuthed())
    {
        updateDeviceList({}, false);
        return;
    }
    auto *network = new Network(session);
    network->setParent(this);
    network->setTimeout(AppSetting::networkTimeout());
    deviceListRequest = network;
    connect(
        network,
        &Network::sPullServiceUUID,
        this,
        [this, network](const QJsonObject &response, const QString &, ServiceOperation, bool ok) {
            deviceListRequest = nullptr;
            network->deleteLater();
            updateDeviceList(response, ok);
        });
    network->pullServiceUUID(uuid(), request, ServiceOperation::Get);
}

class DeviceSortItem : public QStandardItem
{
public:
    DeviceSortItem()
        : QStandardItem()
    {}
    explicit DeviceSortItem(const QString &text)
        : QStandardItem(text)
    {}
    DeviceSortItem(const QIcon &icon, const QString &text)
        : QStandardItem(icon, text)
    {}

    bool operator<(const QStandardItem &other) const override
    {
        const QVariant v1 = data(Qt::UserRole);
        const QVariant v2 = other.data(Qt::UserRole);
        if (v1.isValid() && v2.isValid())
        {
            if (v1.userType() == QMetaType::QDateTime || v2.userType() == QMetaType::QDateTime)
                return v1.toDateTime() < v2.toDateTime();
            if (v1.userType() == QMetaType::Int || v1.userType() == QMetaType::LongLong
                || v1.userType() == QMetaType::Double)
                return v1.toDouble() < v2.toDouble();
            if (v1.userType() == QMetaType::Bool)
                return static_cast<int>(v1.toBool()) < static_cast<int>(v2.toBool());
            return v1.toString().localeAwareCompare(v2.toString()) < 0;
        }

        const QVariant d1 = data(Qt::DisplayRole);
        const QVariant d2 = other.data(Qt::DisplayRole);
        if (d1.userType() == QMetaType::Int || d1.userType() == QMetaType::LongLong
            || d1.userType() == QMetaType::Double)
            return d1.toDouble() < d2.toDouble();
        return text().localeAwareCompare(other.text()) < 0;
    }
};

void MyDeviceService::clearMyDevicesPage(QString text)
{
    delete table->model(); // fix: delete old model before replacing to avoid accumulation
    QStandardItemModel *model = new QStandardItemModel(table);
    table->setModel(model);

    model->setColumnCount(10);

    model->setHorizontalHeaderItem(0, new QStandardItem("ID"));
    model->setHorizontalHeaderItem(1, new QStandardItem("Производитель"));
    model->setHorizontalHeaderItem(2, new QStandardItem("Модель"));
    model->setHorizontalHeaderItem(3, new QStandardItem("Регистрация"));
    model->setHorizontalHeaderItem(4, new QStandardItem("Посл. подключение"));
    model->setHorizontalHeaderItem(5, new QStandardItem("Срок истечения"));
    model->setHorizontalHeaderItem(6, new QStandardItem("Пакетов"));
    model->setHorizontalHeaderItem(7, new QStandardItem("Подключений"));
    model->setHorizontalHeaderItem(8, new QStandardItem("Оплачено"));
    model->setHorizontalHeaderItem(9, new QStandardItem("Гарантия"));

    table->setIconSize(QSize(22, 22));
    table->verticalHeader()->setDefaultSectionSize(34);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSortIndicatorShown(true);
    table->horizontalHeader()->setSectionsClickable(true);
    table->setSortingEnabled(true);

    if (text.isEmpty())
        return;

    model->setRowCount(1);
    for (int col = 0; col < 10; ++col)
    {
        QStandardItem *it = new QStandardItem(col == 1 ? text : "");
        it->setTextAlignment(Qt::AlignCenter);
        it->setForeground(QBrush(ThemeManager::autoColor(QColor("#8E9297"))));
        model->setItem(0, col, it);
    }
}

void MyDeviceService::fillMyDevicesPage()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel *>(table->model());
    if (!model)
        return;
    QList<DeviceItemInfo> items;

    if (actual)
        items << *actual;
    if (expired)
        items << *expired;

    model->removeRows(0, model->rowCount());

    int idx = 0;
    for (const DeviceItemInfo &item : std::as_const(items))
    {
        if (guaranteeFilter->isChecked() && !item.serverQuarantee)
            continue;

        model->insertRow(idx);

        DeviceSortItem *idItem = new DeviceSortItem(QString::number(item.deviceId));
        idItem->setData(item.deviceId, Qt::UserRole);
        idItem->setTextAlignment(Qt::AlignCenter);
        idItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#8E9297"))));

        DeviceSortItem *vendorItem = new DeviceSortItem(createBrandBadgeIcon(item.vendor), item.vendor);
        vendorItem->setData(item.vendor.trimmed().toLower(), Qt::UserRole);
        vendorItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        vendorItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#FFFFFF"))));

        DeviceSortItem *modelItem = new DeviceSortItem(item.model);
        modelItem->setData(item.model.trimmed().toLower(), Qt::UserRole);
        modelItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        modelItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#E3E5E8"))));

        DeviceSortItem *logTimeItem
            = new DeviceSortItem(item.logTime.isValid() ? item.logTime.toString("yyyy-MM-dd HH:mm") : "-");
        logTimeItem->setData(item.logTime, Qt::UserRole);
        logTimeItem->setTextAlignment(Qt::AlignCenter);
        logTimeItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#BAC0CB"))));

        DeviceSortItem *lastConnItem = new DeviceSortItem(
            item.lastConnectTime.isValid() ? item.lastConnectTime.toString("yyyy-MM-dd HH:mm") : "-");
        lastConnItem->setData(item.lastConnectTime, Qt::UserRole);
        lastConnItem->setTextAlignment(Qt::AlignCenter);
        lastConnItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#BAC0CB"))));

        DeviceSortItem *expireItem
            = new DeviceSortItem(item.expire.isValid() ? item.expire.toString("yyyy-MM-dd HH:mm") : "-");
        expireItem->setData(item.expire, Qt::UserRole);
        expireItem->setTextAlignment(Qt::AlignCenter);
        expireItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#BAC0CB"))));

        DeviceSortItem *pkgItem = new DeviceSortItem(QString::number(item.packages));
        pkgItem->setData(item.packages, Qt::UserRole);
        pkgItem->setTextAlignment(Qt::AlignCenter);
        pkgItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#4CC2FF"))));

        DeviceSortItem *connCountItem = new DeviceSortItem(QString::number(item.connectionCount));
        connCountItem->setData(item.connectionCount, Qt::UserRole);
        connCountItem->setTextAlignment(Qt::AlignCenter);
        connCountItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#E3E5E8"))));

        QString payStr = (item.purchasedType == 1)
                             ? "VIP"
                             : ((item.purchasedType == 2) ? QString::number(item.purchasedValue) : "-");
        DeviceSortItem *payItem = new DeviceSortItem(payStr);
        if (item.purchasedType == 1)
            payItem->setIcon(ThemeManager::icon(":/svg/crown"));
        int payRank = (item.purchasedType == 1) ? 999999 : ((item.purchasedType == 2) ? item.purchasedValue : 0);
        payItem->setData(payRank, Qt::UserRole);
        payItem->setTextAlignment(Qt::AlignCenter);
        if (item.purchasedType == 1)
            payItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#FFD700"))));
        else
            payItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#8E9297"))));

        DeviceSortItem *guarItem = new DeviceSortItem(item.serverQuarantee == 1 ? "Активна" : "Истекла");
        guarItem->setIcon(ThemeManager::icon(item.serverQuarantee == 1 ? ":/svg/check" : ":/svg/close"));
        guarItem->setData(item.serverQuarantee == 1 ? 1 : 0, Qt::UserRole);
        guarItem->setTextAlignment(Qt::AlignCenter);
        if (item.serverQuarantee == 1)
            guarItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#00E676"))));
        else
            guarItem->setForeground(QBrush(ThemeManager::autoColor(QColor("#8E9297"))));

        model->setItem(idx, 0, idItem);
        model->setItem(idx, 1, vendorItem);
        model->setItem(idx, 2, modelItem);
        model->setItem(idx, 3, logTimeItem);
        model->setItem(idx, 4, lastConnItem);
        model->setItem(idx, 5, expireItem);
        model->setItem(idx, 6, pkgItem);
        model->setItem(idx, 7, connCountItem);
        model->setItem(idx, 8, payItem);
        model->setItem(idx, 9, guarItem);
        ++idx;
    }

    table->setIconSize(QSize(22, 22));
    table->verticalHeader()->setDefaultSectionSize(34);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSortIndicatorShown(true);
    table->horizontalHeader()->setSectionsClickable(true);
    table->setSortingEnabled(true);
}

void MyDeviceService::updateDeviceList(const QJsonObject &response, bool ok)
{
    QList<DeviceItemInfo> actual {}, expired {};
    if (ok && response["actual"].isArray() && response["expired"].isArray())
    {
        std::function<DeviceItemInfo(const QJsonObject &)> convertToObj = [](const QJsonObject &obj) {
            DeviceItemInfo dit;
            dit.mdkey = obj["mdkey"].toString();
            dit.logTime = QDateTime::fromSecsSinceEpoch(obj["logTime"].toVariant().toULongLong());
            dit.lastConnectTime = QDateTime::fromSecsSinceEpoch(obj["lastConnectTime"].toVariant().toULongLong());
            dit.expire = QDateTime::fromSecsSinceEpoch(obj["expire"].toVariant().toULongLong());
            dit.vendor = obj["vendor"].toString();
            dit.model = obj["model"].toString();
            dit.purchasedType = obj["purchased_type"].toInt();
            dit.purchasedValue = obj["purchased_value"].toInt();
            dit.connectionCount = obj["connectionCount"].toInt();
            dit.packages = obj["packages"].toInt();
            dit.deviceId = obj["devId"].toInt();
            return dit;
        };

        QJsonArray arr = response["actual"].toArray();
        for (auto iter = arr.begin(); iter != arr.end(); ++iter)
        {
            actual << convertToObj(iter->toObject());
            actual.last().serverQuarantee = 1;
        }

        arr = response["expired"].toArray();
        for (auto iter = arr.begin(); iter != arr.end(); ++iter)
        {
            expired << convertToObj(iter->toObject());
            expired.last().serverQuarantee = 0;
        }
    }

    this->actual = std::make_shared<QList<DeviceItemInfo>>(actual);
    this->expired = std::make_shared<QList<DeviceItemInfo>>(expired);
    mInternalData &= ~2;
    if (ok)
    {
        if (actual.empty() && expired.empty())
            clearMyDevicesPage({});
        else
            fillMyDevicesPage();
    }
    else
    {
        clearMyDevicesPage("Ошибка при загрузке.");
    }

    guaranteeFilter->setEnabled(true);
    refreshButton->setEnabled(true);
}

void MyDeviceService::slotQuaranteeUpdate()
{
    QStandardItemModel *model = qobject_cast<QStandardItemModel *>(table->model());
    if (model == nullptr || mInternalData & 2)
        return;
    clearMyDevicesPage({});
    fillMyDevicesPage();
}

MyDeviceService::MyDeviceService(QObject *parent)
    : Service(None, parent)
    , mInternalData(0)
    , table(nullptr)
    , dateEditBegin(nullptr)
    , dateEditEnd(nullptr)
    , refreshButton(nullptr)
    , guaranteeFilter(nullptr)
{}

MyDeviceService::~MyDeviceService() {}

bool MyDeviceService::canStart()
{
    return !(mInternalData & 1);
}

bool MyDeviceService::isStarted()
{
    return (mInternalData & 1);
}

bool MyDeviceService::isFinish()
{
    return false;
}

bool MyDeviceService::start()
{
    if (!canStart() || isStarted()
        || !MainWindow::current->accessUi_page_devices(
            table, dateEditBegin, dateEditEnd, refreshButton, guaranteeFilter)
        || !(table && dateEditBegin && dateEditEnd && refreshButton && guaranteeFilter))
        return false;

    mInternalData |= 1;
    // Set minimum as default.
    dateEditBegin->setDate(QDate(2024, 1, 1));
    // Set maximum as default current date.
    dateEditEnd->setDate(QDate::currentDate());

    guaranteeFilter->setChecked(true);

    QObject::disconnect(refreshButton, &QPushButton::clicked, this, &MyDeviceService::slotRefresh);
    QObject::connect(refreshButton, &QPushButton::clicked, this, &MyDeviceService::slotRefresh);
    QObject::disconnect(guaranteeFilter, &QCheckBox::clicked, this, &MyDeviceService::slotQuaranteeUpdate);
    QObject::connect(guaranteeFilter, &QCheckBox::clicked, this, &MyDeviceService::slotQuaranteeUpdate);
    slotRefresh();
    return true;
}

void MyDeviceService::stop()
{
    if (deviceListRequest)
    {
        deviceListRequest->disconnect(this);
        deviceListRequest->deleteLater();
        deviceListRequest = nullptr;
    }
    mInternalData = 0;
    actual.reset();
    expired.reset();
}
