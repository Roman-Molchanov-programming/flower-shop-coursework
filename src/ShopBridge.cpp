#include "ShopBridge.h"
#include "Accessory.h"
#include "Arrangement.h"
#include "Plant.h"
#include "QrGenerator.h"
#include "exceptions/ShopException.h"
#include "exceptions/StockException.h"
#include "exceptions/ValidationException.h"
#include <QChar>
#include <QColor>
#include <QDateTime>
#include <QFileDialog>
#include <QFont>
#include <QPainter>
#include <QPen>
#include <QPrintDialog>
#include <QPrinter>
#include <QStringList>
#include <QTime>
#include <QUrl>
#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <locale>
#include <numeric>
#include <sstream>

namespace fs = std::filesystem;

namespace {

constexpr int kMaxOrderDaysAhead = 90;
constexpr int kMinPhoneDigits = 7;
constexpr int kMaxPhoneDigits = 15;
constexpr int kMinBouquetStems = 3;
constexpr double kDefaultBudgetByn = 90.0;
constexpr double kDefaultLaborCostByn = 10.0;
constexpr double kBudgetEpsilon = 0.01;
constexpr size_t kMaxQrUtf8Bytes = 190;
constexpr int kQrModulePx = 10;
constexpr int kQrQuietZone = 4;

std::string resolveDataDirectory() {
    std::error_code ec;
#ifdef COURSE_SOURCE_DIR
    const fs::path sourceData = fs::path(COURSE_SOURCE_DIR) / "data";
    fs::create_directories(sourceData, ec);
    if (!ec) {
        return sourceData.string();
    }
#endif
    fs::path cur = fs::current_path(ec);
    for (int depth = 0; depth < 6 && !cur.empty(); ++depth) {
        const fs::path candidate = cur / "data";
        if (fs::exists(candidate / "catalog.txt", ec) ||
            fs::exists(candidate / "suppliers.txt", ec) ||
            fs::exists(candidate / "shop_log.txt", ec)) {
            return candidate.string();
        }
        cur = cur.parent_path();
    }

    const fs::path fallback("data");
    fs::create_directories(fallback, ec);
    return fallback.string();
}

std::string makeSkuPrefix(const std::string& companyName) {
    std::string code;
    for (unsigned char ch : companyName) {
        if (std::isalnum(ch) != 0) {
            code.push_back(static_cast<char>(std::toupper(ch)));
            if (code.size() >= 4) {
                break;
            }
        }
    }
    return "SP-" + (code.empty() ? std::string("SUP") : code);
}

std::string sanitizeFileStem(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (unsigned char ch : raw) {
        if (std::isalnum(ch) != 0 || ch == '-' || ch == '_') {
            out.push_back(static_cast<char>(ch));
        } else {
            out.push_back('_');
        }
    }
    return out.empty() ? std::string("item") : out;
}

std::string truncateUtf8Bytes(const std::string& text, size_t maxBytes) {
    if (text.size() <= maxBytes) {
        return text;
    }
    size_t cut = maxBytes;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0U) == 0x80U) {
        --cut;
    }
    return text.substr(0, cut);
}

QVariantMap supplierToVariantMap(const Supplier& sup, bool includeItemsCount) {
    QVariantMap map;
    map["company"] = QString::fromStdString(sup.getCompanyName());
    map["contact"] = QString::fromStdString(sup.getFullName());
    map["phone"] = QString::fromStdString(sup.getPhone());
    map["requisites"] = QString::fromStdString(sup.getRequisites());
    map["imagePath"] = QString::fromStdString(sup.getImagePath());

    QVariantList catIds;
    QStringList catNames;
    for (auto cat : sup.getCategories()) {
        catIds.append(static_cast<int>(cat));
        catNames.append(QString::fromStdString(categoryNameRu(cat)));
    }
    map["categories"] = catIds;
    map["category"] = sup.getCategories().empty() ? 0 : static_cast<int>(sup.getCategories().front());
    map["categoriesText"] = catNames.join(", ");
    if (includeItemsCount) {
        map["itemsCount"] = static_cast<int>(sup.getOfferedItems().size());
    }
    return map;
}

int oddClampStems(int desired, int maxAllowed) {
    int lim = std::min(desired, maxAllowed);
    if (lim < kMinBouquetStems) {
        return 0;
    }
    if (lim % 2 == 0) {
        --lim;
    }
    return lim >= kMinBouquetStems ? lim : 0;
}

PlantType defaultPlantTypeForCategory(SupplyCategory cat) {
    if (cat == SupplyCategory::DRIED_FLOWERS) {
        return PlantType::DRIED_STABILIZED;
    }
    if (cat == SupplyCategory::POTTED_AND_EXOTIC_PLANTS) {
        return PlantType::POTTED_PLANT;
    }
    return PlantType::CUT_FLOWER;
}

AccessoryType defaultAccessoryTypeForCategory(SupplyCategory cat) {
    if (cat == SupplyCategory::POTS_AND_VASES) {
        return AccessoryType::VASE;
    }
    if (cat == SupplyCategory::CARE_AND_SOIL) {
        return AccessoryType::FERTILIZER_PRESERVATIVE;
    }
    return AccessoryType::RIBBON_PACKAGING;
}

QString formatOrderStatusRu(OrderStatus status) {
    switch (status) {
        case OrderStatus::COMPLETED: return QString::fromUtf8("Выполнен");
        case OrderStatus::CANCELLED: return QString::fromUtf8("Отменён");
        case OrderStatus::ASSEMBLING: return QString::fromUtf8("Сборка");
        case OrderStatus::DELIVERY: return QString::fromUtf8("Доставка");
        case OrderStatus::NEW: return QString::fromUtf8("Новый");
    }
    return QString::fromUtf8("Новый");
}

std::string buildProductQrPayload(const ProductItem& item) {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::fixed << std::setprecision(2);
    oss << item.getSku() << " | " << item.getTitle() << " | " << item.getPrice() << " BYN";
    if (const auto* plant = dynamic_cast<const Plant*>(&item)) {
        if (!plant->getCareOrFreshnessInfo().empty()) {
            oss << " | Уход: " << plant->getCareOrFreshnessInfo();
        }
    } else if (const auto* arr = dynamic_cast<const Arrangement*>(&item)) {
        oss << " | " << arr->getSpecification();
    } else if (const auto* acc = dynamic_cast<const Accessory*>(&item)) {
        oss << " | " << acc->getMaterialOrComposition();
    }
    return truncateUtf8Bytes(oss.str(), kMaxQrUtf8Bytes);
}

std::string buildOrderQrPayload(const Order& order) {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::fixed << std::setprecision(2);
    oss << "Order #" << order.getOrderId()
        << " | " << order.getExecutionDate() << " " << order.getDeliveryTime()
        << " | " << order.calculateTotal() << " BYN"
        << " | " << order.getClient().getFullName()
        << " | " << (order.getDeliveryMethod() == DeliveryMethod::DELIVERY ? "Доставка" : "Самовывоз");
    return truncateUtf8Bytes(oss.str(), kMaxQrUtf8Bytes);
}

struct CompanionCandidate {
    std::string sku;
    std::string title;
    double price = 0.0;
    int maxPerBouquet = 0;
    std::string imagePath;
};

std::vector<CompanionCandidate> findCompatibleCompanions(const Catalog& catalog,
                                                         const ProductItem& favItem,
                                                         int bouquetQty,
                                                         bool favIsDried,
                                                         bool favIsPotted) {
    std::vector<CompanionCandidate> companions;
    for (const auto* item : catalog.getAllItems()) {
        if (item->getTypeTag() != "PLANT" || item->getSku() == favItem.getSku()) {
            continue;
        }
        const int availPerBouquet = item->getStock() / bouquetQty;
        if (availPerBouquet <= 0) {
            continue;
        }
        bool cDried = false;
        bool cPotted = false;
        if (const auto* pl = dynamic_cast<const Plant*>(item)) {
            cDried = (pl->getPlantType() == PlantType::DRIED_STABILIZED);
            cPotted = (pl->getPlantType() == PlantType::POTTED_PLANT || pl->getPlantType() == PlantType::BONSAI);
        }
        if (cDried == favIsDried && cPotted == favIsPotted) {
            companions.push_back(CompanionCandidate{
                item->getSku(), item->getTitle(), item->getPrice(), availPerBouquet, item->getImagePath()});
        }
    }
    return companions;
}

} // namespace

ShopBridge::ShopBridge(QObject* parent)
    : QObject(parent) {
    initPresetSuppliers();

    const std::string resolvedDir = resolveDataDirectory();
    manager.setDataDirectory(resolvedDir);
    std::error_code ec;
    fs::create_directories(fs::path(resolvedDir) / "images" / "qr_labels", ec);

    const bool hasSavedState =
        fs::exists(fs::path(resolvedDir) / "catalog.txt") ||
        fs::exists(fs::path(resolvedDir) / "suppliers.txt") ||
        fs::exists(fs::path(resolvedDir) / "employees.txt");

    bool needsSave = false;
    if (hasSavedState) {
        (void)manager.loadFromFile(resolvedDir);
        if (manager.getEmployees().empty()) {
            Employee adminEmp("Смирнова", "Анна", "Олеговна", "+375291112233",
                              "Старший флорист", "09:00-21:00", EmployeeRole::ADMIN, "admin");
            adminEmp.setPassword("admin");
            manager.addEmployee(adminEmp);

            Employee staffEmp("Ковалёва", "Мария", "Сергеевна", "+375296421830",
                              "Флорист", "10:00-20:00", EmployeeRole::STAFF, "maria");
            staffEmp.setPassword("1234");
            manager.addEmployee(staffEmp);
            needsSave = true;
        }
        nextOrderId = manager.getNextAvailableOrderId();
        if (!manager.getSuppliers().empty()) {
            activeSupplierCompany = QString::fromStdString(manager.getSuppliers().front().getCompanyName());
        }
    } else {
        seedInitialData();
        nextOrderId = manager.getNextAvailableOrderId();
        needsSave = true;
    }

    if (manager.ensureDefaultAdminExists()) {
        needsSave = true;
    }
    if (needsSave) {
        (void)manager.saveToFile(resolvedDir);
    }
}

void ShopBridge::initPresetSuppliers() {
    presetSuppliers = {
        Supplier(
            "Ковалев", "Игорь", "Петрович", "+375293334455",
            "ООО РозаОпт", "УНП 191234567",
            {SupplyCategory::CUT_FLOWERS},
            {
                SupplierCatalogItem{"Роза Эквадор Explorer", "FL-001", SupplyCategory::CUT_FLOWERS, 8.50, true,
                                    PlantType::CUT_FLOWER, "Explorer", "Эквадор", 70.0, "Хранить при +5°C, до 10 дней",
                                    AccessoryType::VASE, "", "", ""},
                SupplierCatalogItem{"Роза Кения Avalanche", "FL-003", SupplyCategory::CUT_FLOWERS, 6.20, true,
                                    PlantType::CUT_FLOWER, "Avalanche", "Кения", 60.0, "Хранить при +5°C, до 9 дней",
                                    AccessoryType::VASE, "", "", ""},
                SupplierCatalogItem{"Эвкалипт Популус", "FL-002", SupplyCategory::CUT_FLOWERS, 6.00, true,
                                    PlantType::CUT_FLOWER, "Populus", "Италия", 55.0, "Прохладное хранение, до 12 дней",
                                    AccessoryType::VASE, "", "", ""}
            }, ""),
        Supplier(
            "Литвинова", "Елена", "Сергеевна", "+375295556677",
            "Ботаника Плюс", "УНП 192345678",
            {SupplyCategory::POTTED_AND_EXOTIC_PLANTS},
            {
                SupplierCatalogItem{"Фикус Бонсай", "PL-010", SupplyCategory::POTTED_AND_EXOTIC_PLANTS, 65.00, true,
                                    PlantType::BONSAI, "Ginseng", "Нидерланды", 35.0, "Умеренный полив, рассеянный свет",
                                    AccessoryType::VASE, "", "", ""},
                SupplierCatalogItem{"Монстера Деликатесная", "PL-011", SupplyCategory::POTTED_AND_EXOTIC_PLANTS, 48.00, true,
                                    PlantType::POTTED_PLANT, "Deliciosa", "Нидерланды", 60.0, "Полив раз в неделю, без сквозняков",
                                    AccessoryType::VASE, "", "", ""}
            }, ""),
        Supplier(
            "Орлов", "Павел", "Викторович", "+375296667788",
            "СухоцветАрт", "УНП 192987654",
            {SupplyCategory::DRIED_FLOWERS},
            {
                SupplierCatalogItem{"Лагурус натуральный", "DR-201", SupplyCategory::DRIED_FLOWERS, 7.50, true,
                                    PlantType::DRIED_STABILIZED, "Ovatus", "Испания", 45.0, "Сухое место, без влаги",
                                    AccessoryType::VASE, "", "", ""}
            }, ""),
        Supplier(
            "Громов", "Денис", "Андреевич", "+375297778899",
            "Керамика и Стекло", "УНП 193456789",
            {SupplyCategory::POTS_AND_VASES},
            {
                SupplierCatalogItem{"Ваза стеклянная цилиндр", "AC-101", SupplyCategory::POTS_AND_VASES, 32.00, false,
                                    PlantType::CUT_FLOWER, "", "", 0.0, "",
                                    AccessoryType::VASE, "Стекло", "25 см x 12 см", ""}
            }, ""),
        Supplier(
            "Соколов", "Артем", "Олегович", "+375298889900",
            "ГрунтУход", "УНП 194001122",
            {SupplyCategory::CARE_AND_SOIL},
            {
                SupplierCatalogItem{"Подкормка Chrysal", "AC-104", SupplyCategory::CARE_AND_SOIL, 2.00, false,
                                    PlantType::CUT_FLOWER, "", "", 0.0, "",
                                    AccessoryType::FERTILIZER_PRESERVATIVE, "Минеральный комплекс", "Саше 10 г", ""}
            }, ""),
        Supplier(
            "Власова", "Ольга", "Ивановна", "+375299990011",
            "ФлораДекор", "УНП 194567890",
            {SupplyCategory::PACKAGING_AND_RIBBONS},
            {
                SupplierCatalogItem{"Лента атласная", "AC-102", SupplyCategory::PACKAGING_AND_RIBBONS, 4.50, false,
                                    PlantType::CUT_FLOWER, "", "", 0.0, "",
                                    AccessoryType::RIBBON_PACKAGING, "Атлас", "2.5 см, рулон 20 м", ""},
                SupplierCatalogItem{"Крафт-бумага флористическая", "AC-103", SupplyCategory::PACKAGING_AND_RIBBONS, 3.20, false,
                                    PlantType::CUT_FLOWER, "", "", 0.0, "",
                                    AccessoryType::RIBBON_PACKAGING, "Крафт", "60 x 60 см", ""}
            }, ""),
        Supplier(
            "Морозова", "Ксения", "Павловна", "+375294441122",
            "КомбоФлора Опт", "УНП 195112233",
            {SupplyCategory::CUT_FLOWERS, SupplyCategory::DRIED_FLOWERS, SupplyCategory::PACKAGING_AND_RIBBONS},
            {
                SupplierCatalogItem{"Пионовидная роза Juliet", "FL-004", SupplyCategory::CUT_FLOWERS, 11.00, true,
                                    PlantType::CUT_FLOWER, "Juliet", "Эквадор", 65.0, "Хранить при +5°C, до 8 дней",
                                    AccessoryType::VASE, "", "", ""},
                SupplierCatalogItem{"Гипсофила белая", "FL-005", SupplyCategory::CUT_FLOWERS, 5.50, true,
                                    PlantType::CUT_FLOWER, "Million Stars", "Нидерланды", 50.0, "Прохладное хранение, до 10 дней",
                                    AccessoryType::VASE, "", "", ""},
                SupplierCatalogItem{"Хлопок натуральный", "DR-202", SupplyCategory::DRIED_FLOWERS, 8.00, true,
                                    PlantType::DRIED_STABILIZED, "Gossypium", "Узбекистан", 40.0, "Беречь от прямого солнца",
                                    AccessoryType::VASE, "", "", ""},
                SupplierCatalogItem{"Пленка матовая корейская", "AC-105", SupplyCategory::PACKAGING_AND_RIBBONS, 3.80, false,
                                    PlantType::CUT_FLOWER, "", "", 0.0, "",
                                    AccessoryType::RIBBON_PACKAGING, "Матовая пленка", "70 x 70 см", ""}
            }, ""),
        Supplier(
            "Волков", "Максим", "Сергеевич", "+375294449988",
            "КомбоСалон Сервис", "УНП 195887766",
            {SupplyCategory::POTS_AND_VASES, SupplyCategory::CARE_AND_SOIL, SupplyCategory::POTTED_AND_EXOTIC_PLANTS},
            {
                SupplierCatalogItem{"Кашпо керамическое белое", "AC-106", SupplyCategory::POTS_AND_VASES, 24.00, false,
                                    PlantType::CUT_FLOWER, "", "", 0.0, "",
                                    AccessoryType::POT_CACHEPOT, "Керамика", "18 см x 16 см", ""},
                SupplierCatalogItem{"Грунт универсальный цветочный", "AC-107", SupplyCategory::CARE_AND_SOIL, 9.50, false,
                                    PlantType::CUT_FLOWER, "", "", 0.0, "",
                                    AccessoryType::SOIL_DRAINAGE, "Торф и перлит", "Пакет 5 л", ""},
                SupplierCatalogItem{"Спатифиллум", "PL-012", SupplyCategory::POTTED_AND_EXOTIC_PLANTS, 29.00, true,
                                    PlantType::POTTED_PLANT, "Sensation", "Нидерланды", 45.0, "Регулярный полив, полутень",
                                    AccessoryType::VASE, "", "", ""}
            }, "")
    };
}

void ShopBridge::seedInitialData() {
    Employee adminEmp("Смирнова", "Анна", "Олеговна", "+375291112233",
                      "Старший флорист", "09:00-21:00", EmployeeRole::ADMIN, "admin");
    adminEmp.setPassword("admin");
    manager.addEmployee(adminEmp);

    Employee staffEmp("Ковалёва", "Мария", "Сергеевна", "+375296421830",
                      "Флорист", "10:00-20:00", EmployeeRole::STAFF, "maria");
    staffEmp.setPassword("1234");
    manager.addEmployee(staffEmp);

    for (const auto& sup : presetSuppliers) {
        if (manager.findSupplierByCompany(sup.getCompanyName()) == nullptr) {
            manager.addSupplier(sup);
        }
    }

    activeSupplierCompany = "ООО РозаОпт";

    manager.getCatalog().addItem(std::make_unique<Plant>(
        "Роза Эквадор Explorer", "FL-001", 8.50, 50, SupplyCategory::CUT_FLOWERS,
        PlantType::CUT_FLOWER, "Explorer", "Эквадор", 70.0, "Хранить при +5°C, до 10 дней"));
    manager.getCatalog().addItem(std::make_unique<Plant>(
        "Эвкалипт Популус", "FL-002", 6.00, 35, SupplyCategory::CUT_FLOWERS,
        PlantType::CUT_FLOWER, "Populus", "Италия", 55.0, "Прохладное хранение, до 12 дней"));
    manager.getCatalog().addItem(std::make_unique<Plant>(
        "Гипсофила белая", "FL-005", 5.50, 40, SupplyCategory::CUT_FLOWERS,
        PlantType::CUT_FLOWER, "Million Stars", "Нидерланды", 50.0, "Прохладное хранение, до 10 дней"));
    manager.getCatalog().addItem(std::make_unique<Plant>(
        "Фикус Бонсай", "PL-010", 65.00, 8, SupplyCategory::POTTED_AND_EXOTIC_PLANTS,
        PlantType::BONSAI, "Ginseng", "Нидерланды", 35.0, "Умеренный полив, рассеянный свет"));
    manager.getCatalog().addItem(std::make_unique<Accessory>(
        "Ваза стеклянная цилиндр", "AC-101", 32.00, 15, SupplyCategory::POTS_AND_VASES,
        AccessoryType::VASE, "Стекло", "25 см x 12 см"));
    manager.getCatalog().addItem(std::make_unique<Accessory>(
        "Лента атласная", "AC-102", 4.50, 40, SupplyCategory::PACKAGING_AND_RIBBONS,
        AccessoryType::RIBBON_PACKAGING, "Атлас", "2.5 см, рулон 20 м"));
    manager.getCatalog().addItem(std::make_unique<Accessory>(
        "Крафт-бумага флористическая", "AC-103", 3.20, 45, SupplyCategory::PACKAGING_AND_RIBBONS,
        AccessoryType::RIBBON_PACKAGING, "Крафт", "60 x 60 см"));
    manager.getCatalog().addItem(std::make_unique<Accessory>(
        "Подкормка Chrysal", "AC-104", 2.00, 100, SupplyCategory::CARE_AND_SOIL,
        AccessoryType::FERTILIZER_PRESERVATIVE, "Минеральный комплекс", "Саше 10 г"));
}

QString ShopBridge::findImagePathForSku(const std::string& sku) const {
    if (const ProductItem* item = manager.getCatalog().findBySku(sku); item != nullptr && !item->getImagePath().empty()) {
        return QString::fromStdString(item->getImagePath());
    }
    for (const auto& sup : manager.getSuppliers()) {
        if (const SupplierCatalogItem* offered = sup.findOfferedItem(sku); offered != nullptr && !offered->imagePath.empty()) {
            return QString::fromStdString(offered->imagePath);
        }
    }
    return {};
}

QString ShopBridge::resolveImageUrl(const QString& relativeImagePath) const {
    const QString rel = relativeImagePath.trimmed();
    if (rel.isEmpty()) {
        return {};
    }
    const fs::path relFs(rel.toStdString());
    const fs::path absPath = relFs.is_absolute() ? relFs : (fs::path(manager.getDataDirectory()) / relFs);
    std::error_code ec;
    if (!fs::exists(absPath, ec)) {
        return {};
    }
    return QUrl::fromLocalFile(QString::fromStdString(fs::weakly_canonical(absPath, ec).string())).toString();
}

QString ShopBridge::saveQrImageToFile(const std::string& payload, const std::string& fileStem) const {
    const QImage qrImg = QrGenerator::renderToImage(payload, kQrModulePx, kQrQuietZone);
    if (qrImg.isNull()) {
        throw ShopException("Не удалось сформировать QR-код");
    }
    std::error_code ec;
    const fs::path qrDir = fs::path(manager.getDataDirectory()) / "images" / "qr_labels";
    fs::create_directories(qrDir, ec);
    const std::string safeStem = sanitizeFileStem(fileStem);
    const fs::path outPath = qrDir / (safeStem + ".png");
    if (!qrImg.save(QString::fromStdString(outPath.string()), "PNG")) {
        throw ShopException("Не удалось сохранить изображение QR-кода");
    }
    return resolveImageUrl(QString::fromStdString("images/qr_labels/" + safeStem + ".png"));
}

bool ShopBridge::printQrCard(const QString& dialogTitle,
                             const QString& heading,
                             const QString& subtitle,
                             const QString& footerText,
                             const std::string& qrPayload) {
    const QImage qrImg = QrGenerator::renderToImage(qrPayload, kQrModulePx, kQrQuietZone);
    if (qrImg.isNull()) {
        throw ShopException("Не удалось сформировать QR-код для печати");
    }

    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dialog(&printer);
    dialog.setWindowTitle(dialogTitle);
    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    QPainter painter(&printer);
    if (!painter.isActive()) {
        throw ShopException("Не удалось инициализировать печать");
    }

    const QRect pageRect = printer.pageRect(QPrinter::DevicePixel).toRect();
    const int cardW = qMin(static_cast<int>(pageRect.width() * 0.72), 920);
    const int cardH = qMin(static_cast<int>(pageRect.height() * 0.68), 1140);
    const QRect cardRect(pageRect.center().x() - cardW / 2,
                         pageRect.center().y() - cardH / 2,
                         cardW, cardH);

    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(QColor("#909752"), 4));
    painter.setBrush(QColor("#FDFCF8"));
    painter.drawRoundedRect(cardRect, 24, 24);

    QFont titleFont = painter.font();
    titleFont.setPointSize(16);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(QColor("#3E2614"));
    painter.drawText(QRect(cardRect.left() + 24, cardRect.top() + 28, cardRect.width() - 48, 48),
                     Qt::AlignCenter | Qt::TextWordWrap, heading);

    QFont subFont = painter.font();
    subFont.setPointSize(11);
    subFont.setBold(false);
    painter.setFont(subFont);
    painter.setPen(QColor("#6E563E"));
    painter.drawText(QRect(cardRect.left() + 24, cardRect.top() + 80, cardRect.width() - 48, 44),
                     Qt::AlignCenter | Qt::TextWordWrap, subtitle);

    const int qrSize = qMin(cardRect.width() - 140, cardRect.height() - 250);
    const QRect qrRect(cardRect.center().x() - qrSize / 2, cardRect.top() + 132, qrSize, qrSize);
    painter.drawImage(qrRect, qrImg.scaled(qrSize, qrSize, Qt::KeepAspectRatio, Qt::FastTransformation));

    QFont footFont = painter.font();
    footFont.setPointSize(10);
    footFont.setBold(true);
    painter.setFont(footFont);
    painter.setPen(QColor("#3E2614"));
    painter.drawText(QRect(cardRect.left() + 24, qrRect.bottom() + 14, cardRect.width() - 48, 46),
                     Qt::AlignCenter | Qt::TextWordWrap, footerText);

    painter.end();
    emit notification(QString::fromUtf8("QR-бирка отправлена на печать"), false);
    return true;
}

QVariantMap ShopBridge::generateProductQrLabel(const QString& sku) {
    QVariantMap res;
    res["ok"] = false;
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const std::string skuStd = sku.trimmed().toStdString();
        const ProductItem* item = manager.getCatalog().findBySku(skuStd);
        if (item == nullptr) {
            throw ValidationException("Товар не найден в каталоге");
        }
        const std::string payload = buildProductQrPayload(*item);
        const QString imgUrl = saveQrImageToFile(payload, "item_" + skuStd);

        res["ok"] = true;
        res["sku"] = QString::fromStdString(item->getSku());
        res["title"] = QString::fromStdString(item->getTitle());
        res["subtitle"] = QString::fromStdString(item->getSpecification());
        res["priceText"] = QString::number(item->getPrice(), 'f', 2) + " BYN";
        res["payloadText"] = QString::fromStdString(payload);
        res["imageUrl"] = imgUrl;
        return res;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return res;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return res;
    }
}

bool ShopBridge::printProductQrLabel(const QString& sku) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const ProductItem* item = manager.getCatalog().findBySku(sku.trimmed().toStdString());
        if (item == nullptr) {
            throw ValidationException("Товар не найден в каталоге");
        }
        return printQrCard(
            QString::fromUtf8("Печать QR-бирки товара"),
            QString::fromStdString(item->getTitle()),
            QString::fromStdString(item->getSku()) + " • " + QString::number(item->getPrice(), 'f', 2) + " BYN",
            QString::fromStdString(item->getSpecification()),
            buildProductQrPayload(*item));
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

QVariantMap ShopBridge::generateOrderQrReceipt(int orderId) {
    QVariantMap res;
    res["ok"] = false;
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const Order* order = manager.findOrderById(orderId);
        if (order == nullptr) {
            throw ValidationException("Заказ не найден");
        }
        const std::string payload = buildOrderQrPayload(*order);
        const QString imgUrl = saveQrImageToFile(payload, "order_" + std::to_string(orderId));

        res["ok"] = true;
        res["orderId"] = order->getOrderId();
        res["title"] = QString::fromUtf8("Заказ №") + QString::number(order->getOrderId()) +
                       " — " + QString::fromStdString(order->getClient().getFullName());
        res["subtitle"] = QString::fromStdString(order->getExecutionDate() + " " + order->getDeliveryTime()) +
                          " • " + QString::number(order->calculateTotal(), 'f', 2) + " BYN";
        res["payloadText"] = QString::fromStdString(payload);
        res["imageUrl"] = imgUrl;
        return res;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return res;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return res;
    }
}

bool ShopBridge::printOrderQrReceipt(int orderId) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const Order* order = manager.findOrderById(orderId);
        if (order == nullptr) {
            throw ValidationException("Заказ не найден");
        }
        const QString methodStr = (order->getDeliveryMethod() == DeliveryMethod::DELIVERY)
                                      ? (QString::fromUtf8("Доставка: ") + QString::fromStdString(order->getClient().getDeliveryAddress()))
                                      : QString::fromUtf8("Самовывоз (салон)");
        return printQrCard(
            QString::fromUtf8("Печать QR-квитанции заказа"),
            QString::fromUtf8("Заказ №") + QString::number(order->getOrderId()),
            QString::fromStdString(order->getClient().getFullName()) + " • " +
                QString::number(order->calculateTotal(), 'f', 2) + " BYN",
            QString::fromStdString(order->getExecutionDate() + " " + order->getDeliveryTime()) + " • " + methodStr,
            buildOrderQrPayload(*order));
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

QString ShopBridge::pickAndAttachImage(const QString& entityKind, const QString& entityKey) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const QString keyTrimmed = entityKey.trimmed();
        if (keyTrimmed.isEmpty()) {
            throw ValidationException("Не указан идентификатор товара или поставщика для фото");
        }

        const QString selectedLocal = QFileDialog::getOpenFileName(
            nullptr,
            QString::fromUtf8("Выберите изображение"),
            QString(),
            QString::fromUtf8("Изображения (*.png *.jpg *.jpeg *.webp *.bmp);;Все файлы (*)"));

        if (selectedLocal.isEmpty()) {
            return {};
        }

        const fs::path srcPath(selectedLocal.toStdString());
        std::error_code ec;
        if (!fs::exists(srcPath, ec) || !fs::is_regular_file(srcPath, ec)) {
            throw ValidationException("Выбранный файл изображения не найден");
        }

        std::string ext = srcPath.extension().string();
        if (ext.empty()) {
            ext = ".png";
        }
        const fs::path imagesDir = fs::path(manager.getDataDirectory()) / "images";
        fs::create_directories(imagesDir, ec);

        const std::string fileName = sanitizeFileStem(keyTrimmed.toStdString()) + ext;
        fs::copy_file(srcPath, imagesDir / fileName, fs::copy_options::overwrite_existing, ec);
        if (ec) {
            throw ShopException("Не удалось скопировать файл в data/images: " + ec.message());
        }

        const std::string relPath = "images/" + fileName;
        if (entityKind.trimmed().toLower() == "supplier") {
            if (!isAdmin()) {
                throw ValidationException("Изменение фото поставщика доступно только администратору");
            }
            if (!manager.setSupplierImagePath(keyTrimmed.toStdString(), relPath)) {
                throw ValidationException("Поставщик не найден для обновления фото");
            }
        } else {
            const bool updatedCatalog = manager.setCatalogItemImagePath(keyTrimmed.toStdString(), relPath);
            (void)manager.syncOfferedItemImagePath(keyTrimmed.toStdString(), relPath);
            if (!updatedCatalog) {
                throw ValidationException("Товар с артикулом " + keyTrimmed.toStdString() + " не найден в каталоге");
            }
        }

        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit supplierSelectionChanged();
        emit draftChanged();
        emit cartChanged();
        emit notification(QString::fromUtf8("Фото сохранено: data/") + QString::fromStdString(relPath), false);
        return QString::fromStdString(relPath);
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return {};
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return {};
    }
}

bool ShopBridge::removeImage(const QString& entityKind, const QString& entityKey) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const QString keyTrimmed = entityKey.trimmed();
        if (keyTrimmed.isEmpty()) {
            throw ValidationException("Не указан идентификатор товара или поставщика для удаления фото");
        }

        std::string oldRelPath;
        if (entityKind.trimmed().toLower() == "supplier") {
            if (!isAdmin()) {
                throw ValidationException("Удаление фото поставщика доступно только администратору");
            }
            if (const Supplier* sup = manager.findSupplierByCompany(keyTrimmed.toStdString()); sup != nullptr) {
                oldRelPath = sup->getImagePath();
            }
            if (!manager.setSupplierImagePath(keyTrimmed.toStdString(), "")) {
                throw ValidationException("Поставщик не найден для удаления фото");
            }
        } else {
            if (const ProductItem* item = manager.getCatalog().findBySku(keyTrimmed.toStdString()); item != nullptr) {
                oldRelPath = item->getImagePath();
            }
            if (!manager.setCatalogItemImagePath(keyTrimmed.toStdString(), "")) {
                throw ValidationException("Товар с артикулом " + keyTrimmed.toStdString() + " не найден в каталоге");
            }
            (void)manager.syncOfferedItemImagePath(keyTrimmed.toStdString(), "");
        }

        if (!oldRelPath.empty()) {
            std::error_code ec;
            const fs::path absOld = fs::path(manager.getDataDirectory()) / fs::path(oldRelPath);
            if (fs::exists(absOld, ec) && fs::is_regular_file(absOld, ec)) {
                fs::remove(absOld, ec);
            }
        }

        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit supplierSelectionChanged();
        emit draftChanged();
        emit cartChanged();
        emit notification(QString::fromUtf8("Фото удалено"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

void ShopBridge::validateExecutionDate(const QString& dateStr) const {
    const QDate parsed = QDate::fromString(dateStr.trimmed(), "yyyy-MM-dd");
    if (!parsed.isValid()) {
        throw ValidationException("Введите дату в формате ГГГГ-ММ-ДД");
    }
    const QDate today = QDate::currentDate();
    if (parsed < today) {
        throw ValidationException("Дата заказа не может быть в прошлом");
    }
    if (parsed > today.addDays(kMaxOrderDaysAhead)) {
        throw ValidationException("Дата заказа не может быть дальше 90 дней вперед");
    }
}

void ShopBridge::validateFullName(const QString& fullName) const {
    const QString trimmed = fullName.trimmed();
    if (trimmed.isEmpty()) {
        throw ValidationException("Введите ФИО");
    }
    for (int i = 0; i < trimmed.size(); ++i) {
        const QChar ch = trimmed.at(i);
        if (ch.isDigit()) {
            throw ValidationException("В ФИО не допускаются цифры");
        }
        if (ch == QChar('-')) {
            const bool hasPrevLetter = (i > 0) && trimmed.at(i - 1).isLetter();
            const bool hasNextLetter = (i + 1 < trimmed.size()) && trimmed.at(i + 1).isLetter();
            if (!hasPrevLetter || !hasNextLetter) {
                throw ValidationException("Дефис в ФИО допустим только между буквами");
            }
        } else if (!ch.isSpace() && !ch.isLetter()) {
            throw ValidationException("В ФИО допускаются только буквы, пробелы и дефис между буквами");
        }
    }
}

void ShopBridge::validatePhone(const QString& phone) const {
    const QString trimmed = phone.trimmed();
    if (trimmed.isEmpty()) {
        throw ValidationException("Укажите контактный телефон");
    }
    int digitCount = 0;
    for (int i = 0; i < trimmed.size(); ++i) {
        const QChar ch = trimmed.at(i);
        if (ch.isDigit()) {
            ++digitCount;
        } else if (ch == QChar('+')) {
            if (i != 0) {
                throw ValidationException("Символ '+' в телефоне допустим только в начале номера");
            }
        } else if (ch != QChar(' ') && ch != QChar('-') && ch != QChar('(') && ch != QChar(')')) {
            throw ValidationException("В телефоне допускаются только цифры, '+', пробелы, скобки и дефис");
        }
    }
    if (digitCount < kMinPhoneDigits || digitCount > kMaxPhoneDigits) {
        throw ValidationException("Телефон должен содержать от 7 до 15 цифр (например, +375291234567)");
    }
}

void ShopBridge::validateDeliveryTime(const QString& timeStr, const QString& dateStr) const {
    const QString trimmed = timeStr.trimmed();
    if (trimmed.isEmpty()) {
        throw ValidationException("Укажите время доставки или самовывоза (ЧЧ:ММ)");
    }
    QTime parsed = QTime::fromString(trimmed, "HH:mm");
    if (!parsed.isValid()) {
        parsed = QTime::fromString(trimmed, "H:mm");
    }
    if (!parsed.isValid()) {
        throw ValidationException("Введите корректное время в формате ЧЧ:ММ");
    }

    const QDate parsedDate = QDate::fromString(dateStr.trimmed(), "yyyy-MM-dd");
    const QDateTime nowDt = QDateTime::currentDateTime();
    if (parsedDate.isValid() && parsedDate == nowDt.date()) {
        const QTime nowTime = nowDt.time();
        const QTime normalizedParsed(parsed.hour(), parsed.minute(), 0);
        const QTime normalizedNow(nowTime.hour(), nowTime.minute(), 0);
        if (normalizedParsed <= normalizedNow) {
            throw ValidationException(
                QString("Время заказа на сегодня должно быть позже текущего времени (" + nowTime.toString("HH:mm") + ")").toStdString());
        }
    }
}

QString ShopBridge::getActiveSupplierCompany() const {
    return activeSupplierCompany;
}

QVariantList ShopBridge::getCatalogItems() const {
    QVariantList list;
    for (const auto* item : manager.getCatalog().getAllItems()) {
        QVariantMap map;
        map["sku"] = QString::fromStdString(item->getSku());
        map["title"] = QString::fromStdString(item->getTitle());
        map["price"] = item->getPrice();
        map["stock"] = item->getStock();
        map["category"] = static_cast<int>(item->getCategory());
        map["typeTag"] = QString::fromStdString(item->getTypeTag());
        map["spec"] = QString::fromStdString(item->getSpecification());
        map["imagePath"] = QString::fromStdString(item->getImagePath());
        list.append(map);
    }
    return list;
}

QVariantList ShopBridge::getAvailableFlowers() const {
    QVariantList list;
    for (const auto* item : manager.getCatalog().getAllItems()) {
        if (item->getTypeTag() == "PLANT") {
            QVariantMap map;
            map["sku"] = QString::fromStdString(item->getSku());
            map["title"] = QString::fromStdString(item->getTitle());
            map["price"] = item->getPrice();
            map["stock"] = item->getStock();
            map["imagePath"] = QString::fromStdString(item->getImagePath());
            list.append(map);
        }
    }
    return list;
}

QVariantList ShopBridge::getAvailableAccessories() const {
    QVariantList list;
    for (const auto* item : manager.getCatalog().getAllItems()) {
        if (item->getTypeTag() == "ACCESSORY" && item->getStock() > 0) {
            QVariantMap map;
            map["sku"] = QString::fromStdString(item->getSku());
            map["title"] = QString::fromStdString(item->getTitle());
            map["price"] = item->getPrice();
            map["stock"] = item->getStock();
            map["category"] = static_cast<int>(item->getCategory());
            map["imagePath"] = QString::fromStdString(item->getImagePath());
            list.append(map);
        }
    }
    return list;
}

QString ShopBridge::getNextBouquetSku() const {
    int maxNum = 0;
    for (const auto* item : manager.getCatalog().getAllItems()) {
        const QString s = QString::fromStdString(item->getSku());
        if (s.startsWith("BQ-") && s.size() > 3) {
            bool ok = false;
            const int num = s.mid(3).toInt(&ok);
            if (ok) {
                maxNum = std::max(maxNum, num);
            }
        }
    }
    return QString("BQ-%1").arg(maxNum + 1, 3, 10, QChar('0'));
}

QVariantMap ShopBridge::evaluateBouquetQuality(int bouquetQuantity) const {
    std::vector<std::pair<std::string, int>> comps;
    comps.reserve(bouquetDraftEntries.size());
    for (const auto& [sku, qty] : bouquetDraftEntries) {
        comps.emplace_back(sku.toStdString(), qty);
    }

    const BouquetQualityReport report = manager.analyzeBouquetQuality(comps, std::max(1, bouquetQuantity));
    QStringList lines;
    for (const auto& w : report.warnings) {
        lines.append(QString::fromStdString(w));
    }
    for (const auto& t : report.tips) {
        lines.append(QString::fromStdString(t));
    }

    QVariantMap out;
    out["isEmpty"] = bouquetDraftEntries.empty();
    out["hasWarnings"] = !report.warnings.empty();
    out["warningCount"] = static_cast<int>(report.warnings.size());
    out["totalStems"] = report.totalStems;
    out["isEvenCount"] = report.isEvenCount;
    out["evenStems"] = report.isEvenCount;
    out["hasCareConflict"] = report.hasCareConflict;
    out["hasConflict"] = report.hasCareConflict;
    out["missingCare"] = report.missingCare;
    out["missingWrap"] = report.missingWrap;
    out["missingCareOrPackaging"] = report.missingCareOrPackaging;
    out["hasStockShortage"] = report.hasStockShortage;
    out["maxPossibleBouquets"] = report.maxPossibleBouquets;
    out["bottleneckTitle"] = QString::fromStdString(report.bottleneckTitle);
    out["bottleneckSupplierHint"] = QString::fromStdString(report.bottleneckSupplierHint);
    out["lines"] = lines;
    return out;
}

QVariantMap ShopBridge::recommendBouquets(const QString& favoriteSku, double maxBudget, int bouquetQuantity) const {
    const int bQty = std::max(1, bouquetQuantity);
    const double budget = maxBudget > 0.0 ? maxBudget : kDefaultBudgetByn;
    const std::string targetSku = favoriteSku.trimmed().toStdString();

    QVariantMap payload;
    payload["statusMessage"] = QString();
    payload["insufficientStock"] = false;
    payload["options"] = QVariantList{};

    if (targetSku.empty()) {
        payload["statusMessage"] = QString::fromUtf8("Выберите любимый цветок для быстрого подбора.");
        return payload;
    }

    const ProductItem* favItem = manager.getCatalog().findBySku(targetSku);
    if (favItem == nullptr) {
        payload["statusMessage"] = QString::fromUtf8("Выбранный цветок не найден в каталоге.");
        payload["insufficientStock"] = true;
        return payload;
    }

    const int favStock = favItem->getStock();
    const int totalNeededForMin = kMinBouquetStems * bQty;
    if (favStock < totalNeededForMin) {
        payload["insufficientStock"] = true;
        payload["statusMessage"] = QString::fromUtf8("Недостаточно «") +
                                   QString::fromStdString(favItem->getTitle()) +
                                   QString::fromUtf8("»: на складе ") + QString::number(favStock) +
                                   QString::fromUtf8(" шт., нужно минимум ") + QString::number(totalNeededForMin) +
                                   QString::fromUtf8(" шт.");
        return payload;
    }

    bool favIsDried = false;
    bool favIsPotted = false;
    if (const auto* pl = dynamic_cast<const Plant*>(favItem)) {
        favIsDried = (pl->getPlantType() == PlantType::DRIED_STABILIZED);
        favIsPotted = (pl->getPlantType() == PlantType::POTTED_PLANT || pl->getPlantType() == PlantType::BONSAI);
    }

    const auto companions = findCompatibleCompanions(manager.getCatalog(), *favItem, bQty, favIsDried, favIsPotted);
    const int maxFavPerBouquet = favStock / bQty;
    const double unitBudget = std::max(0.0, (budget / static_cast<double>(bQty)) - kDefaultLaborCostByn);

    const auto appendOption = [&](QVariantList& outList,
                                  const QString& variantTitle,
                                  const QString& style,
                                  const std::vector<std::pair<std::string, int>>& comps) {
        double flowersUnitSum = 0.0;
        QStringList labels;
        QVariantList compVariants;
        for (const auto& [cSku, cQty] : comps) {
            const ProductItem* p = (cQty > 0) ? manager.getCatalog().findBySku(cSku) : nullptr;
            if (p == nullptr) {
                continue;
            }
            flowersUnitSum += p->getPrice() * static_cast<double>(cQty);
            labels.append(QString::fromStdString(p->getTitle()) + " ×" + QString::number(cQty));
            compVariants.append(QVariantMap{{"sku", QString::fromStdString(cSku)}, {"quantity", cQty}});
        }
        if (compVariants.isEmpty()) {
            return;
        }
        const double totalEstimate = (flowersUnitSum + kDefaultLaborCostByn) * static_cast<double>(bQty);
        const BouquetQualityReport qRep = manager.analyzeBouquetQuality(comps, bQty);
        outList.append(QVariantMap{
            {"title", variantTitle},
            {"style", style},
            {"compositionText", labels.join(", ")},
            {"estimatedPrice", totalEstimate},
            {"withinBudget", totalEstimate <= budget + kBudgetEpsilon},
            {"hasWarnings", !qRep.warnings.empty()},
            {"components", compVariants}
        });
    };

    QVariantList options;
    const int compactQty = oddClampStems(kMinBouquetStems, maxFavPerBouquet);
    if (compactQty > 0) {
        appendOption(options,
                     QString::fromUtf8("Компактный (") + QString::number(compactQty) + QString::fromUtf8(" шт.)"),
                     QString::fromUtf8("Минимализм"),
                     {{favItem->getSku(), compactQty}});
    }
    if (compactQty > 0 && !companions.empty() && companions.front().maxPerBouquet >= 2) {
        appendOption(options,
                     QString::fromUtf8("Авторский микс"),
                     favIsDried ? QString::fromUtf8("Эко-сухоцвет") : QString::fromUtf8("Авторский"),
                     {{favItem->getSku(), compactQty}, {companions.front().sku, 2}});
    }

    const int desiredLush = (favItem->getPrice() > 0.0 && unitBudget > 0.0)
                                ? std::max(5, static_cast<int>(unitBudget / favItem->getPrice()))
                                : 5;
    int lushQty = oddClampStems(desiredLush, maxFavPerBouquet);
    if (lushQty <= compactQty) {
        lushQty = oddClampStems(compactQty + 2, maxFavPerBouquet);
    }
    if (lushQty > compactQty) {
        appendOption(options,
                     QString::fromUtf8("Пышный (") + QString::number(lushQty) + QString::fromUtf8(" шт.)"),
                     QString::fromUtf8("Классический"),
                     {{favItem->getSku(), lushQty}});
    }

    payload["options"] = options;
    return payload;
}

bool ShopBridge::applyRecommendationToDraft(const QVariantList& components,
                                            const QString& suggestedTitle,
                                            const QString& suggestedStyle) {
    if (!isAuthenticated()) {
        emit notification(QString::fromUtf8("Требуется авторизация сотрудника"), true);
        return false;
    }
    bouquetDraftEntries.clear();
    for (const QVariant& v : components) {
        const QVariantMap map = v.toMap();
        const QString sku = map.value("sku").toString().trimmed();
        const int qty = map.value("quantity").toInt();
        if (!sku.isEmpty() && qty > 0) {
            bouquetDraftEntries.emplace_back(sku, qty);
        }
    }
    const QString logInfo = suggestedTitle.trimmed().isEmpty()
                                ? QString::fromUtf8("Подборка применена")
                                : (suggestedTitle.trimmed() + " (" + suggestedStyle.trimmed() + ")");
    manager.appendLog("ПОДБОР_БУКЕТА", logInfo.toStdString());
    emit draftChanged();
    emit dataChanged();
    emit notification(QString::fromUtf8("Вариант применён в состав букета"), false);
    return true;
}

QVariantList ShopBridge::getPresetSuppliersList() const {
    QVariantList list;
    for (const auto& sup : presetSuppliers) {
        list.append(supplierToVariantMap(sup, true));
    }
    return list;
}

QVariantList ShopBridge::getSuppliersList() const {
    QVariantList list;
    for (const auto& sup : manager.getSuppliers()) {
        list.append(supplierToVariantMap(sup, false));
    }
    return list;
}

QVariantList ShopBridge::getSelectedSupplierItems() const {
    QVariantList list;
    const Supplier* sup = manager.findSupplierByCompany(activeSupplierCompany.toStdString());
    if (sup == nullptr) {
        return list;
    }
    for (const auto& item : sup->getOfferedItems()) {
        QVariantMap map;
        map["sku"] = QString::fromStdString(item.sku);
        map["title"] = QString::fromStdString(item.title);
        map["category"] = static_cast<int>(item.category);
        map["suggestedRetailPrice"] = item.suggestedRetailPrice;
        map["isPlant"] = item.isPlant;
        map["imagePath"] = item.imagePath.empty() ? findImagePathForSku(item.sku) : QString::fromStdString(item.imagePath);
        list.append(map);
    }
    return list;
}

QVariantList ShopBridge::getPurchaseDraft() const {
    QVariantList list;
    const std::string supKey = activeSupplierCompany.trimmed().toStdString();
    const Supplier* sup = manager.findSupplierByCompany(supKey);
    const auto draftIt = purchaseDraftsBySupplier.find(supKey);
    if (draftIt == purchaseDraftsBySupplier.end()) {
        return list;
    }
    for (const auto& line : draftIt->second) {
        QVariantMap map;
        map["sku"] = QString::fromStdString(line.sku);
        map["quantity"] = line.quantity;
        const SupplierCatalogItem* offered = (sup != nullptr) ? sup->findOfferedItem(line.sku) : nullptr;
        map["title"] = (offered != nullptr) ? QString::fromStdString(offered->title) : QString::fromStdString(line.sku);
        map["price"] = (offered != nullptr) ? offered->suggestedRetailPrice : 0.0;
        map["imagePath"] = (offered != nullptr && !offered->imagePath.empty())
                               ? QString::fromStdString(offered->imagePath)
                               : findImagePathForSku(line.sku);
        list.append(map);
    }
    return list;
}

QVariantList ShopBridge::getAllPurchaseDrafts() const {
    QVariantList list;
    for (const auto& [supCompany, lines] : purchaseDraftsBySupplier) {
        const Supplier* sup = manager.findSupplierByCompany(supCompany);
        for (const auto& line : lines) {
            if (line.quantity <= 0) {
                continue;
            }
            QVariantMap map;
            map["supplier"] = QString::fromStdString(supCompany);
            map["sku"] = QString::fromStdString(line.sku);
            map["quantity"] = line.quantity;
            const SupplierCatalogItem* offered = (sup != nullptr) ? sup->findOfferedItem(line.sku) : nullptr;
            map["title"] = (offered != nullptr) ? QString::fromStdString(offered->title) : QString::fromStdString(line.sku);
            const double unitPrice = (offered != nullptr) ? offered->suggestedRetailPrice : 0.0;
            map["price"] = unitPrice;
            map["lineTotal"] = unitPrice * static_cast<double>(line.quantity);
            map["imagePath"] = (offered != nullptr && !offered->imagePath.empty())
                                   ? QString::fromStdString(offered->imagePath)
                                   : findImagePathForSku(line.sku);
            list.append(map);
        }
    }
    return list;
}

QVariantList ShopBridge::getBouquetDraft() const {
    QVariantList list;
    for (const auto& [sku, qty] : bouquetDraftEntries) {
        QVariantMap map;
        map["sku"] = sku;
        map["quantity"] = qty;
        const ProductItem* item = manager.getCatalog().findBySku(sku.toStdString());
        map["title"] = (item != nullptr) ? QString::fromStdString(item->getTitle()) : sku;
        map["unitPrice"] = (item != nullptr) ? item->getPrice() : 0.0;
        map["stock"] = (item != nullptr) ? item->getStock() : 0;
        map["category"] = (item != nullptr) ? static_cast<int>(item->getCategory()) : -1;
        map["isAccessory"] = (item != nullptr) && (item->getTypeTag() == "ACCESSORY");
        bool isPotted = false;
        bool isDried = false;
        if (const auto* plant = dynamic_cast<const Plant*>(item)) {
            isPotted = (plant->getPlantType() == PlantType::POTTED_PLANT ||
                        plant->getPlantType() == PlantType::BONSAI);
            isDried = (plant->getPlantType() == PlantType::DRIED_STABILIZED);
        }
        map["isPotted"] = isPotted;
        map["isDried"] = isDried;
        map["imagePath"] = (item != nullptr) ? QString::fromStdString(item->getImagePath()) : QString();
        list.append(map);
    }
    return list;
}

QVariantList ShopBridge::getCartItems() const {
    QVariantList list;
    for (const auto& entry : cart) {
        QVariantMap map;
        map["sku"] = entry.sku;
        map["title"] = entry.title;
        map["unitPrice"] = entry.unitPrice;
        map["quantity"] = entry.quantity;
        map["lineTotal"] = entry.unitPrice * static_cast<double>(entry.quantity);
        const QString curImg = findImagePathForSku(entry.sku.toStdString());
        map["imagePath"] = !curImg.isEmpty() ? curImg : entry.imagePath;
        list.append(map);
    }
    return list;
}

double ShopBridge::getCartTotal() const {
    return std::accumulate(
        cart.begin(), cart.end(), 0.0,
        [](double sum, const CartEntry& entry) {
            return sum + entry.unitPrice * static_cast<double>(entry.quantity);
        });
}

QVariantList ShopBridge::getOrdersList() const {
    QVariantList list;
    for (const auto& order : manager.getOrders()) {
        QVariantMap map;
        map["orderId"] = order.getOrderId();
        map["client"] = QString::fromStdString(order.getClient().getFullName());
        map["phone"] = QString::fromStdString(order.getClient().getPhone());
        map["executionDate"] = QString::fromStdString(order.getExecutionDate());
        map["deliveryTime"] = QString::fromStdString(order.getDeliveryTime());
        map["isDelivery"] = (order.getDeliveryMethod() == DeliveryMethod::DELIVERY);
        map["methodText"] = (order.getDeliveryMethod() == DeliveryMethod::DELIVERY)
                                ? (QString::fromUtf8("Доставка: ") + QString::fromStdString(order.getClient().getDeliveryAddress()))
                                : QString::fromUtf8("Самовывоз");
        map["total"] = order.calculateTotal();
        map["status"] = static_cast<int>(order.getStatus());
        map["cancelled"] = (order.getStatus() == OrderStatus::CANCELLED);
        map["completed"] = (order.getStatus() == OrderStatus::COMPLETED);
        map["employee"] = QString::fromStdString(order.getEmployee().getFullName());
        map["statusText"] = formatOrderStatusRu(order.getStatus());

        QStringList itemsSummary;
        for (const auto& line : order.getLines()) {
            itemsSummary.append(QString::fromStdString(line.title) + " ×" + QString::number(line.quantity));
        }
        map["itemsSummary"] = itemsSummary.join(", ");
        list.append(map);
    }
    return list;
}

void ShopBridge::selectSupplier(const QString& company) {
    const QString trimmed = company.trimmed();
    if (activeSupplierCompany != trimmed) {
        activeSupplierCompany = trimmed;
        manager.appendLog("ВЫБОР_ПОСТАВЩИКА", trimmed.toStdString());
        emit supplierSelectionChanged();
        emit draftChanged();
        emit dataChanged();
    }
}

bool ShopBridge::setItemStock(const QString& sku, int newStock) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const std::string skuStd = sku.trimmed().toStdString();
        const ProductItem* item = manager.getCatalog().findBySku(skuStd);
        const int oldStock = (item != nullptr) ? item->getStock() : 0;
        const std::string title = (item != nullptr) ? item->getTitle() : skuStd;
        manager.getCatalog().setItemStock(skuStd, newStock);
        manager.appendLog("ОСТАТОК_ИЗМЕНЕН", title + " [" + skuStd + "]: " +
                          std::to_string(oldStock) + " -> " + std::to_string(newStock));
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit notification(QString::fromUtf8("Остаток обновлён"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::removeCatalogItem(const QString& sku) {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Удаление позиций из каталога доступно только администратору"), true);
        return false;
    }
    const std::string skuStd = sku.trimmed().toStdString();
    const ProductItem* item = manager.getCatalog().findBySku(skuStd);
    const std::string info = (item != nullptr) ? (item->getTitle() + " [" + skuStd + "]") : skuStd;
    if (!manager.getCatalog().removeItemBySku(skuStd)) {
        emit notification(QString::fromUtf8("Не удалось удалить позицию"), true);
        return false;
    }
    std::erase_if(cart, [&sku](const CartEntry& c) { return c.sku == sku; });
    std::erase_if(bouquetDraftEntries, [&sku](const auto& p) { return p.first == sku; });
    manager.appendLog("КАТАЛОГ_УДАЛЕН", info);
    (void)manager.saveToFile(manager.getDataDirectory());
    emit dataChanged();
    emit draftChanged();
    emit cartChanged();
    emit notification(QString::fromUtf8("Позиция удалена из каталога"), false);
    return true;
}

bool ShopBridge::addPresetSupplier(const QString& presetCompany) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Управление поставщиками доступно только администратору");
        }
        const std::string target = presetCompany.trimmed().toStdString();
        if (target.empty()) {
            throw ValidationException("Выберите поставщика из списка");
        }
        const auto it = std::ranges::find_if(presetSuppliers, [&target](const Supplier& s) {
            return s.getCompanyName() == target;
        });
        if (it == presetSuppliers.end()) {
            throw ValidationException("Выбранный поставщик не найден в списке шаблонов");
        }
        manager.addSupplier(*it);
        activeSupplierCompany = QString::fromStdString(it->getCompanyName());
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit supplierSelectionChanged();
        emit notification(QString::fromUtf8("Поставщик добавлен из списка"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::createCustomSupplier(const QString& lastName,
                                      const QString& firstName,
                                      const QString& middleName,
                                      const QString& phone,
                                      const QString& company,
                                      const QString& requisites,
                                      int categoryIndex,
                                      const QVariantList& chosenPresetItems,
                                      const QVariantMap& customItem) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Управление поставщиками доступно только администратору");
        }
        const std::string compStd = company.trimmed().toStdString();
        const std::string lastStd = lastName.trimmed().toStdString();
        if (compStd.empty() || lastStd.empty()) {
            throw ValidationException("Укажите название компании и фамилию поставщика");
        }
        if (categoryIndex < 0 || categoryIndex > 5) {
            throw ValidationException("Выберите категорию поставок");
        }
        const auto cat = static_cast<SupplyCategory>(categoryIndex);
        const bool isPlant = isPlantSupplyCategory(cat);
        const std::string prefix = makeSkuPrefix(compStd);

        std::vector<SupplierCatalogItem> items;
        for (const QVariant& v : chosenPresetItems) {
            const std::string titleStd = v.toString().trimmed().toStdString();
            if (titleStd.empty()) {
                continue;
            }
            const SupplierCatalogItem* templateMatch = nullptr;
            for (const auto& presetSup : presetSuppliers) {
                for (const auto& offered : presetSup.getOfferedItems()) {
                    if (offered.title == titleStd && offered.category == cat) {
                        templateMatch = &offered;
                        break;
                    }
                }
                if (templateMatch != nullptr) {
                    break;
                }
            }
            if (templateMatch != nullptr) {
                SupplierCatalogItem copy = *templateMatch;
                copy.sku = prefix + "-" + std::to_string(items.size() + 1);
                if (const ProductItem* catMatch = manager.getCatalog().findBySku(templateMatch->sku)) {
                    copy.imagePath = catMatch->getImagePath();
                }
                items.push_back(std::move(copy));
            } else {
                items.push_back(SupplierCatalogItem{
                    titleStd, prefix + "-" + std::to_string(items.size() + 1), cat, 15.00, isPlant,
                    defaultPlantTypeForCategory(cat), "Стандарт", "Беларусь", 50.0, "Стандартное хранение",
                    defaultAccessoryTypeForCategory(cat), "Композитный материал", "Стандарт", ""});
            }
        }

        const QString customTitle = customItem.value("title").toString().trimmed();
        if (!customTitle.isEmpty()) {
            const double customPrice = customItem.value("price", 15.0).toDouble();
            if (customPrice <= 0.0) {
                throw ValidationException("Цена нового товара поставщика должна быть больше нуля");
            }
            const QString customSpec = customItem.value("spec").toString().trimmed();
            const std::string specStr = customSpec.isEmpty() ? std::string("Стандарт") : customSpec.toStdString();
            items.push_back(SupplierCatalogItem{
                customTitle.toStdString(), prefix + "-" + std::to_string(items.size() + 1), cat, customPrice, isPlant,
                defaultPlantTypeForCategory(cat), specStr, "Беларусь", 50.0, specStr,
                defaultAccessoryTypeForCategory(cat), specStr, specStr,
                customItem.value("imagePath").toString().trimmed().toStdString()});
        }

        if (items.empty()) {
            throw ValidationException("Выберите хотя бы один товар из категории или создайте новый товар");
        }

        manager.addSupplier(Supplier(
            lastStd, firstName.trimmed().toStdString(), middleName.trimmed().toStdString(),
            phone.trimmed().toStdString(), compStd, requisites.trimmed().toStdString(),
            {cat}, std::move(items), ""));

        activeSupplierCompany = company.trimmed();
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit supplierSelectionChanged();
        emit notification(QString::fromUtf8("Поставщик и его прайс-лист созданы"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::updateSupplier(const QString& originalCompany,
                                const QString& lastName,
                                const QString& firstName,
                                const QString& middleName,
                                const QString& phone,
                                const QString& company,
                                const QString& requisites) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Управление поставщиками доступно только администратору");
        }
        if (company.trimmed().isEmpty() || lastName.trimmed().isEmpty()) {
            throw ValidationException("Укажите компанию и фамилию поставщика");
        }
        const std::string origKey = originalCompany.trimmed().toStdString();
        const std::string newKey = company.trimmed().toStdString();
        const Supplier* existing = manager.findSupplierByCompany(origKey);
        if (existing == nullptr) {
            throw ValidationException("Исходный поставщик не найден");
        }
        Supplier updated(
            lastName.trimmed().toStdString(), firstName.trimmed().toStdString(),
            middleName.trimmed().toStdString(), phone.trimmed().toStdString(),
            newKey, requisites.trimmed().toStdString(),
            existing->getCategories(), existing->getOfferedItems(), existing->getImagePath());
        if (!manager.updateSupplier(origKey, updated)) {
            throw ValidationException("Не удалось обновить данные поставщика");
        }
        if (origKey != newKey) {
            if (auto draftIt = purchaseDraftsBySupplier.find(origKey); draftIt != purchaseDraftsBySupplier.end()) {
                auto& dst = purchaseDraftsBySupplier[newKey];
                dst.insert(dst.end(), draftIt->second.begin(), draftIt->second.end());
                purchaseDraftsBySupplier.erase(draftIt);
            }
        }
        if (activeSupplierCompany == originalCompany.trimmed()) {
            activeSupplierCompany = company.trimmed();
        }
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit supplierSelectionChanged();
        emit draftChanged();
        emit notification(QString::fromUtf8("Данные поставщика обновлены"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

QString ShopBridge::getLogs(int maxLines) const {
    const auto entries = manager.readLogs(maxLines > 0 ? static_cast<size_t>(maxLines) : 200);
    if (entries.empty()) {
        return QString::fromUtf8("Журнал операций пока пуст.");
    }
    QStringList out;
    for (const auto& e : entries) {
        out.append(QString::fromStdString(e));
    }
    return out.join("\n");
}

QString ShopBridge::readRootLog() {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Просмотр журнала событий доступен только администратору"), true);
        return {};
    }
    const fs::path logPath = fs::path(manager.getDataDirectory()) / "shop_log.txt";
    manager.appendLog("ОТКРЫТ_ЖУРНАЛ", logPath.string());
    return getLogs(250);
}

QString ShopBridge::readRootReport() {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Просмотр сводного отчёта доступен только администратору"), true);
        return {};
    }
    const fs::path reportPath = fs::path(manager.getDataDirectory()) / "shop_report.txt";
    (void)manager.generateReportToFile(reportPath.string());
    manager.appendLog("ОТКРЫТ_ОТЧЁТ", reportPath.string());
    emit dataChanged();
    return QString::fromStdString(manager.buildSummaryReportText());
}

bool ShopBridge::removeSupplier(const QString& company) {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Управление поставщиками доступно только администратору"), true);
        return false;
    }
    const QString trimmed = company.trimmed();
    if (!manager.removeSupplierByCompany(trimmed.toStdString())) {
        emit notification(QString::fromUtf8("Не удалось удалить поставщика"), true);
        return false;
    }
    purchaseDraftsBySupplier.erase(trimmed.toStdString());
    if (activeSupplierCompany == trimmed) {
        activeSupplierCompany = manager.getSuppliers().empty()
                                    ? QString()
                                    : QString::fromStdString(manager.getSuppliers().front().getCompanyName());
    }
    (void)manager.saveToFile(manager.getDataDirectory());
    emit dataChanged();
    emit supplierSelectionChanged();
    emit draftChanged();
    emit notification(QString::fromUtf8("Поставщик удалён"), false);
    return true;
}

bool ShopBridge::addSupplierItemToPurchase(const QString& sku, int quantity) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Оформление закупок доступно только администратору");
        }
        const QString cleanSku = sku.trimmed();
        if (cleanSku.isEmpty() || quantity <= 0) {
            throw ValidationException("Выберите товар поставщика и укажите количество (> 0)");
        }
        const std::string supKey = activeSupplierCompany.trimmed().toStdString();
        const std::string skuStd = cleanSku.toStdString();
        const Supplier* sup = manager.findSupplierByCompany(supKey);
        if (sup == nullptr || !sup->canSupplySku(skuStd)) {
            throw ValidationException("Выбранный товар недоступен у этого поставщика");
        }
        auto& draftList = purchaseDraftsBySupplier[supKey];
        const auto it = std::ranges::find_if(draftList, [&skuStd](const PurchaseOrderLine& l) {
            return l.sku == skuStd;
        });
        if (it != draftList.end()) {
            it->quantity += quantity;
        } else {
            draftList.push_back(PurchaseOrderLine{skuStd, quantity});
        }
        manager.appendLog("ЧЕРНОВИК_ЗАКУПКИ", supKey + ": +" + std::to_string(quantity) + " [" + skuStd + "]");
        emit draftChanged();
        emit dataChanged();
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

void ShopBridge::clearPurchaseDraft() {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Управление закупками доступно только администратору"), true);
        return;
    }
    purchaseDraftsBySupplier[activeSupplierCompany.trimmed().toStdString()].clear();
    manager.appendLog("ОЧИСТКА_ЧЕРНОВИКА_ЗАКУПКИ", activeSupplierCompany.trimmed().toStdString());
    emit draftChanged();
    emit dataChanged();
}

void ShopBridge::clearAllPurchaseDrafts() {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Управление закупками доступно только администратору"), true);
        return;
    }
    purchaseDraftsBySupplier.clear();
    manager.appendLog("ОЧИСТКА_ВСЕХ_ЧЕРНОВИКОВ_ЗАКУПКИ", "Все черновики закупок очищены");
    emit draftChanged();
    emit dataChanged();
}

bool ShopBridge::confirmPurchase(const QString& supplierCompany) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Проведение закупок доступно только администратору");
        }
        const std::string supKey = supplierCompany.trimmed().toStdString();
        const auto draftIt = purchaseDraftsBySupplier.find(supKey);
        const auto linesToProcess = (draftIt != purchaseDraftsBySupplier.end())
                                        ? draftIt->second
                                        : std::vector<PurchaseOrderLine>{};
        manager.processPurchaseFromSupplier(supKey, linesToProcess);
        purchaseDraftsBySupplier[supKey].clear();
        (void)manager.saveToFile(manager.getDataDirectory());
        emit draftChanged();
        emit dataChanged();
        emit notification(QString::fromUtf8("Закупка проведена, остатки обновлены"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::confirmAllPurchases() {
    try {
        if (!isAdmin()) {
            throw ValidationException("Проведение закупок доступно только администратору");
        }
        bool anyConfirmed = false;
        for (auto& [supKey, lines] : purchaseDraftsBySupplier) {
            if (!lines.empty()) {
                manager.processPurchaseFromSupplier(supKey, lines);
                lines.clear();
                anyConfirmed = true;
            }
        }
        if (!anyConfirmed) {
            throw ValidationException("Нет позиций в черновиках закупок");
        }
        (void)manager.saveToFile(manager.getDataDirectory());
        emit draftChanged();
        emit dataChanged();
        emit notification(QString::fromUtf8("Все закупки проведены"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::addBouquetComponent(const QString& sku, int quantity) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const QString cleanSku = sku.trimmed();
        if (cleanSku.isEmpty() || quantity <= 0) {
            throw ValidationException("Выберите позицию и укажите количество (> 0)");
        }
        const ProductItem* item = manager.getCatalog().findBySku(cleanSku.toStdString());
        if (item == nullptr) {
            throw ValidationException("Товар с таким артикулом не найден в каталоге");
        }
        const auto it = std::ranges::find_if(bouquetDraftEntries, [&cleanSku](const auto& p) {
            return p.first == cleanSku;
        });
        if (it != bouquetDraftEntries.end()) {
            it->second += quantity;
        } else {
            bouquetDraftEntries.emplace_back(cleanSku, quantity);
        }
        manager.appendLog("СОСТАВ_БУКЕТА_ДОБАВЛЕН", item->getTitle() + " [" + cleanSku.toStdString() + "] +" + std::to_string(quantity));
        emit draftChanged();
        emit dataChanged();
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::setBouquetComponentQuantity(const QString& sku, int newQuantity) {
    if (!isAuthenticated()) {
        emit notification(QString::fromUtf8("Требуется авторизация сотрудника"), true);
        return false;
    }
    const QString cleanSku = sku.trimmed();
    if (newQuantity <= 0) {
        removeBouquetComponent(cleanSku);
        return true;
    }
    const auto it = std::ranges::find_if(bouquetDraftEntries, [&cleanSku](const auto& p) {
        return p.first == cleanSku;
    });
    if (it == bouquetDraftEntries.end()) {
        return false;
    }
    it->second = newQuantity;
    emit draftChanged();
    emit dataChanged();
    return true;
}

void ShopBridge::removeBouquetComponent(const QString& sku) {
    if (!isAuthenticated()) {
        emit notification(QString::fromUtf8("Требуется авторизация сотрудника"), true);
        return;
    }
    const QString cleanSku = sku.trimmed();
    const size_t removed = std::erase_if(bouquetDraftEntries, [&cleanSku](const auto& p) {
        return p.first == cleanSku;
    });
    if (removed > 0) {
        manager.appendLog("СОСТАВ_БУКЕТА_УДАЛЕН", cleanSku.toStdString());
        emit draftChanged();
        emit dataChanged();
    }
}

void ShopBridge::clearBouquetDraft() {
    if (!isAuthenticated()) {
        emit notification(QString::fromUtf8("Требуется авторизация сотрудника"), true);
        return;
    }
    bouquetDraftEntries.clear();
    manager.appendLog("СОСТАВ_БУКЕТА_ОЧИЩЕН", "Черновик букета очищен");
    emit draftChanged();
    emit dataChanged();
}

bool ShopBridge::createBouquet(const QString& title,
                               const QString& sku,
                               int bouquetQuantity,
                               double laborCost,
                               const QString& style) {
    if (!isAuthenticated()) {
        emit notification(QString::fromUtf8("Требуется авторизация сотрудника"), true);
        return false;
    }
    const QString resolvedSku = sku.trimmed().isEmpty() ? getNextBouquetSku() : sku.trimmed();
    const QString resolvedTitle = title.trimmed().isEmpty() ? (QString::fromUtf8("Букет ") + resolvedSku) : title.trimmed();
    const QString resolvedStyle = style.trimmed().isEmpty() ? QString::fromUtf8("Классический") : style.trimmed();

    std::vector<std::pair<std::string, int>> comps;
    comps.reserve(bouquetDraftEntries.size());
    for (const auto& [compSku, qty] : bouquetDraftEntries) {
        comps.emplace_back(compSku.toStdString(), qty);
    }

    try {
        manager.assembleBouquet(
            resolvedTitle.toStdString(), resolvedSku.toStdString(),
            bouquetQuantity, laborCost, resolvedStyle.toStdString(), comps);
        bouquetDraftEntries.clear();
        (void)manager.saveToFile(manager.getDataDirectory());
        emit draftChanged();
        emit dataChanged();
        emit notification(QString::fromUtf8("Букет собран и добавлен в каталог (") + resolvedSku + ")", false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::addToCart(const QString& sku, int quantity) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        const QString cleanSku = sku.trimmed();
        if (cleanSku.isEmpty() || quantity <= 0) {
            throw ValidationException("Укажите артикул и количество (> 0)");
        }
        const ProductItem* item = manager.getCatalog().findBySku(cleanSku.toStdString());
        if (item == nullptr) {
            throw ValidationException("Товар не найден в каталоге");
        }
        const auto existingIt = std::ranges::find_if(cart, [&cleanSku](const CartEntry& c) {
            return c.sku == cleanSku;
        });
        const int currentInCart = (existingIt != cart.end()) ? existingIt->quantity : 0;
        if (item->getStock() < currentInCart + quantity) {
            throw StockException("Недостаточно товара на складе");
        }
        if (existingIt != cart.end()) {
            existingIt->quantity += quantity;
        } else {
            cart.push_back(CartEntry{
                cleanSku, QString::fromStdString(item->getTitle()),
                item->getPrice(), quantity, QString::fromStdString(item->getImagePath())});
        }
        manager.appendLog("КОРЗИНА_ДОБАВЛЕНО", item->getTitle() + " [" + cleanSku.toStdString() + "] +" + std::to_string(quantity));
        emit cartChanged();
        emit dataChanged();
        emit notification(QString::fromUtf8("Добавлено в корзину"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::updateCartQuantity(const QString& sku, int newQuantity) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        if (newQuantity <= 0) {
            removeFromCart(sku);
            return true;
        }
        const ProductItem* item = manager.getCatalog().findBySku(sku.toStdString());
        if (item == nullptr) {
            throw ValidationException("Товар не найден в каталоге");
        }
        if (item->getStock() < newQuantity) {
            throw StockException("Превышен остаток на складе");
        }
        const auto it = std::ranges::find_if(cart, [&sku](const CartEntry& entry) {
            return entry.sku == sku;
        });
        if (it == cart.end()) {
            return false;
        }
        it->quantity = newQuantity;
        emit cartChanged();
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

void ShopBridge::removeFromCart(const QString& sku) {
    if (!isAuthenticated()) {
        return;
    }
    std::erase_if(cart, [&sku](const CartEntry& c) { return c.sku == sku; });
    manager.appendLog("КОРЗИНА_УДАЛЕНО", sku.toStdString());
    emit cartChanged();
    emit dataChanged();
}

void ShopBridge::clearCart() {
    if (!isAuthenticated()) {
        return;
    }
    cart.clear();
    manager.appendLog("КОРЗИНА_ОЧИЩЕНА", "Корзина очищена");
    emit cartChanged();
    emit dataChanged();
}

bool ShopBridge::isAuthenticated() const {
    return !currentEmployeeLogin.empty() && manager.findEmployeeByLogin(currentEmployeeLogin) != nullptr;
}

bool ShopBridge::isAdmin() const {
    if (currentEmployeeLogin.empty()) {
        return false;
    }
    const Employee* emp = manager.findEmployeeByLogin(currentEmployeeLogin);
    return emp != nullptr && emp->getRole() == EmployeeRole::ADMIN;
}

QString ShopBridge::currentEmployeeName() const {
    if (currentEmployeeLogin.empty()) {
        return {};
    }
    const Employee* emp = manager.findEmployeeByLogin(currentEmployeeLogin);
    return (emp != nullptr) ? QString::fromStdString(emp->getFullName()) : QString();
}

bool ShopBridge::loginWithPassword(const QString& login, const QString& password) {
    const Employee* emp = manager.findEmployeeByLogin(login.trimmed().toStdString());
    if (emp == nullptr || !emp->verifyPassword(password.toStdString())) {
        return false;
    }
    currentEmployeeLogin = emp->getLogin();
    manager.appendLog("АВТОРИЗАЦИЯ", emp->getFullName() + " вошёл в систему");
    emit authChanged();
    emit dataChanged();
    emit notification(QString::fromUtf8("Вход выполнен: ") + QString::fromStdString(emp->getFullName()), false);
    return true;
}

void ShopBridge::logout() {
    if (!currentEmployeeLogin.empty()) {
        if (const Employee* emp = manager.findEmployeeByLogin(currentEmployeeLogin); emp != nullptr) {
            manager.appendLog("ВЫХОД", emp->getFullName() + " вышел из системы");
        }
    }
    currentEmployeeLogin.clear();
    emit authChanged();
}

QVariantList ShopBridge::getEmployeesList() const {
    QVariantList list;
    for (const auto& emp : manager.getEmployees()) {
        QVariantMap map;
        map["lastName"] = QString::fromStdString(emp.getLastName());
        map["firstName"] = QString::fromStdString(emp.getFirstName());
        map["middleName"] = QString::fromStdString(emp.getMiddleName());
        map["fullName"] = QString::fromStdString(emp.getFullName());
        map["phone"] = QString::fromStdString(emp.getPhone());
        map["position"] = QString::fromStdString(emp.getPosition());
        map["shift"] = QString::fromStdString(emp.getShift());
        const bool adminRole = (emp.getRole() == EmployeeRole::ADMIN);
        map["roleIndex"] = adminRole ? 1 : 0;
        map["roleName"] = adminRole ? QString::fromUtf8("Админ") : QString::fromUtf8("Сотрудник");
        map["login"] = QString::fromStdString(emp.getLogin());
        list.append(map);
    }
    return list;
}

QVariantMap ShopBridge::addEmployeeWithAuth(const QString& lastName,
                                            const QString& firstName,
                                            const QString& middleName,
                                            const QString& phone,
                                            const QString& position,
                                            const QString& shift,
                                            int roleIndex,
                                            const QString& login,
                                            const QString& password) {
    QVariantMap res;
    res["ok"] = false;
    try {
        if (!isAdmin()) {
            throw ValidationException("Доступ разрешён только администратору");
        }
        validateFullName(lastName);
        if (firstName.trimmed().isEmpty()) {
            throw ValidationException("Введите имя сотрудника");
        }
        validateFullName(firstName);
        if (!middleName.trimmed().isEmpty()) {
            validateFullName(middleName);
        }
        if (!phone.trimmed().isEmpty()) {
            validatePhone(phone);
        }
        const std::string loginStd = login.trimmed().toStdString();
        if (loginStd.empty()) {
            throw ValidationException("Введите логин сотрудника");
        }
        if (password.isEmpty()) {
            throw ValidationException("Введите пароль сотрудника");
        }
        if (manager.findEmployeeByLogin(loginStd) != nullptr) {
            throw ValidationException("Сотрудник с таким логином уже существует");
        }

        const EmployeeRole roleVal = (roleIndex == 1) ? EmployeeRole::ADMIN : EmployeeRole::STAFF;
        Employee emp(lastName.trimmed().toStdString(),
                     firstName.trimmed().toStdString(),
                     middleName.trimmed().toStdString(),
                     phone.trimmed().toStdString(),
                     position.trimmed().isEmpty() ? "Флорист" : position.trimmed().toStdString(),
                     shift.trimmed().isEmpty() ? "09:00-21:00" : shift.trimmed().toStdString(),
                     roleVal, loginStd);
        emp.setPassword(password.toStdString());
        manager.addEmployee(emp);
        manager.appendLog("СОТРУДНИК_ДОБАВЛЕН", emp.getFullName() + " (" + emp.getLogin() + ")");
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit notification(QString::fromUtf8("Сотрудник добавлен: ") + QString::fromStdString(emp.getFullName()), false);

        res["ok"] = true;
        res["message"] = QString::fromUtf8("Сотрудник создан");
        return res;
    } catch (const ShopException& ex) {
        res["message"] = QString::fromStdString(ex.getMessage());
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return res;
    } catch (const std::exception& ex) {
        res["message"] = QString::fromUtf8(ex.what());
        emit notification(QString::fromUtf8(ex.what()), true);
        return res;
    }
}

bool ShopBridge::updateEmployee(const QString& originalLogin,
                                const QString& lastName,
                                const QString& firstName,
                                const QString& middleName,
                                const QString& phone,
                                const QString& position,
                                const QString& shift,
                                int roleIndex,
                                const QString& login,
                                bool changePassword,
                                const QString& newPassword) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Доступ разрешён только администратору");
        }
        const std::string origStd = originalLogin.trimmed().toStdString();
        const Employee* existing = manager.findEmployeeByLogin(origStd);
        if (existing == nullptr) {
            throw ValidationException("Сотрудник не найден");
        }
        validateFullName(lastName);
        if (firstName.trimmed().isEmpty()) {
            throw ValidationException("Введите имя сотрудника");
        }
        validateFullName(firstName);
        if (!middleName.trimmed().isEmpty()) {
            validateFullName(middleName);
        }
        if (!phone.trimmed().isEmpty()) {
            validatePhone(phone);
        }
        const std::string newLoginStd = login.trimmed().toStdString();
        if (newLoginStd.empty()) {
            throw ValidationException("Введите логин сотрудника");
        }

        const EmployeeRole roleVal = (roleIndex == 1) ? EmployeeRole::ADMIN : EmployeeRole::STAFF;
        if (existing->getRole() == EmployeeRole::ADMIN && roleVal != EmployeeRole::ADMIN) {
            const auto adminCount = std::ranges::count_if(manager.getEmployees(), [](const Employee& emp) {
                return emp.getRole() == EmployeeRole::ADMIN;
            });
            if (adminCount <= 1) {
                throw ValidationException("Нельзя понизить единственного администратора системы");
            }
        }

        Employee updated(lastName.trimmed().toStdString(),
                         firstName.trimmed().toStdString(),
                         middleName.trimmed().toStdString(),
                         phone.trimmed().toStdString(),
                         position.trimmed().toStdString(),
                         shift.trimmed().toStdString(),
                         roleVal, newLoginStd,
                         existing->getPasswordHash(), existing->getPasswordSalt());

        if (changePassword) {
            if (newPassword.isEmpty()) {
                throw ValidationException("Введите новый пароль");
            }
            updated.setPassword(newPassword.toStdString());
        }

        if (!manager.updateEmployeeByLogin(origStd, updated)) {
            throw ValidationException("Не удалось обновить данные сотрудника");
        }
        if (currentEmployeeLogin == origStd) {
            currentEmployeeLogin = newLoginStd;
            emit authChanged();
        }

        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit notification(QString::fromUtf8("Данные сотрудника обновлены"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::removeEmployee(const QString& login) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Доступ разрешён только администратору");
        }
        const std::string loginStd = login.trimmed().toStdString();
        if (loginStd == currentEmployeeLogin) {
            throw ValidationException("Нельзя удалить текущего авторизованного администратора");
        }
        if (!manager.removeEmployeeByLogin(loginStd)) {
            throw ValidationException("Сотрудник не найден");
        }
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit notification(QString::fromUtf8("Сотрудник удалён"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::checkoutCart(const QString& clientName,
                              const QString& clientPhone,
                              const QString& executionDate,
                              const QString& deliveryTime,
                              bool isDelivery,
                              const QString& deliveryAddress) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника для оформления заказа");
        }
        const Employee* activeEmp = manager.findEmployeeByLogin(currentEmployeeLogin);
        if (activeEmp == nullptr) {
            throw ValidationException("Нет доступного сотрудника для оформления заказа");
        }
        validateFullName(clientName);
        validatePhone(clientPhone);
        validateExecutionDate(executionDate);
        validateDeliveryTime(deliveryTime, executionDate);
        if (isDelivery && deliveryAddress.trimmed().isEmpty()) {
            throw ValidationException("Укажите адрес доставки");
        }

        std::vector<std::pair<std::string, int>> lines;
        lines.reserve(cart.size());
        for (const auto& entry : cart) {
            lines.emplace_back(entry.sku.toStdString(), entry.quantity);
        }

        const QStringList nameParts = clientName.trimmed().split(' ', Qt::SkipEmptyParts);
        const std::string cLast = nameParts.isEmpty() ? clientName.trimmed().toStdString() : nameParts.at(0).toStdString();
        const std::string cFirst = nameParts.size() > 1 ? nameParts.at(1).toStdString() : std::string{};
        const std::string cMiddle = nameParts.size() > 2 ? nameParts.mid(2).join(' ').toStdString() : std::string{};
        const std::string addressStd = isDelivery ? deliveryAddress.trimmed().toStdString() : "Самовывоз (салон)";
        const Client client(cLast, cFirst, cMiddle, clientPhone.trimmed().toStdString(), addressStd);
        const DeliveryMethod method = isDelivery ? DeliveryMethod::DELIVERY : DeliveryMethod::PICKUP;

        manager.createOrder(
            nextOrderId, *activeEmp, client,
            executionDate.trimmed().toStdString(),
            deliveryTime.trimmed().toStdString(),
            method, lines);

        nextOrderId = manager.getNextAvailableOrderId();
        cart.clear();
        (void)manager.saveToFile(manager.getDataDirectory());
        emit cartChanged();
        emit dataChanged();
        emit notification(QString::fromUtf8("Заказ успешно оформлен"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::completeOrder(int orderId) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        manager.completeOrder(orderId);
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit notification(QString::fromUtf8("Заказ отмечен как выполненный"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::cancelOrder(int orderId) {
    try {
        if (!isAuthenticated()) {
            throw ValidationException("Требуется авторизация сотрудника");
        }
        manager.cancelOrder(orderId);
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit notification(QString::fromUtf8("Заказ отменён, остатки возвращены на склад"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::deleteOrder(int orderId) {
    try {
        if (!isAdmin()) {
            throw ValidationException("Удаление заказов доступно только администратору");
        }
        manager.deleteOrder(orderId);
        nextOrderId = manager.getNextAvailableOrderId();
        (void)manager.saveToFile(manager.getDataDirectory());
        emit dataChanged();
        emit notification(QString::fromUtf8("Заказ удалён"), false);
        return true;
    } catch (const ShopException& ex) {
        emit notification(QString::fromStdString(ex.getMessage()), true);
        return false;
    } catch (const std::exception& ex) {
        emit notification(QString::fromUtf8(ex.what()), true);
        return false;
    }
}

bool ShopBridge::saveData(const QString& dirPath) {
    if (!isAuthenticated()) {
        emit notification(QString::fromUtf8("Требуется авторизация сотрудника"), true);
        return false;
    }
    const std::string target = dirPath.trimmed().isEmpty() ? manager.getDataDirectory() : dirPath.trimmed().toStdString();
    const bool ok = manager.saveToFile(target);
    emit dataChanged();
    emit notification(ok ? QString::fromUtf8("Данные сохранены") : QString::fromUtf8("Ошибка сохранения данных"), !ok);
    return ok;
}

bool ShopBridge::loadData(const QString& dirPath) {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Загрузка данных доступна только администратору"), true);
        return false;
    }
    const std::string target = dirPath.trimmed().isEmpty() ? manager.getDataDirectory() : dirPath.trimmed().toStdString();
    const bool ok = manager.loadFromFile(target);
    if (ok) {
        nextOrderId = manager.getNextAvailableOrderId();
        if (activeSupplierCompany.trimmed().isEmpty() && !manager.getSuppliers().empty()) {
            activeSupplierCompany = QString::fromStdString(manager.getSuppliers().front().getCompanyName());
        }
        emit supplierSelectionChanged();
        emit dataChanged();
        emit notification(QString::fromUtf8("Данные загружены"), false);
    } else {
        emit notification(QString::fromUtf8("Ошибка загрузки данных"), true);
    }
    return ok;
}

QString ShopBridge::getReportPreview() const {
    return QString::fromStdString(manager.buildSummaryReportText());
}

bool ShopBridge::exportReport(const QString& filePath) {
    if (!isAdmin()) {
        emit notification(QString::fromUtf8("Экспорт отчёта доступен только администратору"), true);
        return false;
    }
    const fs::path target = filePath.trimmed().isEmpty()
                                ? (fs::path(manager.getDataDirectory()) / "shop_report.txt")
                                : fs::path(filePath.trimmed().toStdString());
    const bool ok = manager.generateReportToFile(target.string());
    emit dataChanged();
    emit notification(ok ? (QString::fromUtf8("Отчёт сохранён в файл: ") + QString::fromStdString(target.string()))
                         : QString::fromUtf8("Не удалось сформировать отчёт"), !ok);
    return ok;
}
