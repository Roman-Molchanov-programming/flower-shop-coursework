#include "FlowerShopManager.h"
#include "Accessory.h"
#include "Arrangement.h"
#include "Plant.h"
#include "exceptions/OrderException.h"
#include "exceptions/StockException.h"
#include "exceptions/ValidationException.h"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <memory>
#include <sstream>
#include <utility>

namespace {

constexpr int kLowStockThreshold = 5;
constexpr size_t kReportLogEntriesCount = 15;
constexpr int kMaxCategoryIndex = 5;
constexpr int kMaxDeliveryMethodIndex = 1;
constexpr int kMaxOrderStatusIndex = 4;

std::string trimField(std::string value) {
    auto isTrimChar = [](unsigned char ch) {
        return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
    };
    while (!value.empty() && isTrimChar(static_cast<unsigned char>(value.front()))) {
        value.erase(value.begin());
    }
    while (!value.empty() && isTrimChar(static_cast<unsigned char>(value.back()))) {
        value.pop_back();
    }
    return value;
}

std::vector<std::string> splitLine(const std::string& line, char delimiter) {
    std::string cleaned = line;
    while (!cleaned.empty() && (cleaned.back() == '\r' || cleaned.back() == '\n')) {
        cleaned.pop_back();
    }
    std::vector<std::string> tokens;
    std::stringstream ss(cleaned);
    std::string token;
    while (std::getline(ss, token, delimiter)) {
        tokens.push_back(trimField(std::move(token)));
    }
    if (!cleaned.empty() && cleaned.back() == delimiter) {
        tokens.emplace_back("");
    }
    return tokens;
}

std::string sanitizeField(std::string value) {
    for (char& ch : value) {
        if (ch == ';' || ch == '|' || ch == '^' || ch == '\n' || ch == '\r') {
            ch = ' ';
        }
    }
    return trimField(std::move(value));
}

std::string currentTimestampString() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#ifdef _WIN32
    localtime_s(&tmBuf, &nowTime);
#else
    localtime_r(&nowTime, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

bool tryParseInt(const std::string& raw, int& out) {
    const std::string s = trimField(raw);
    if (s.empty()) {
        return false;
    }
    std::istringstream iss(s);
    iss.imbue(std::locale::classic());
    int parsed = 0;
    if (!(iss >> parsed)) {
        return false;
    }
    char extra = 0;
    if (iss >> extra) {
        return false;
    }
    out = parsed;
    return true;
}

bool tryParseDouble(const std::string& raw, double& out) {
    std::string s = trimField(raw);
    if (s.empty()) {
        return false;
    }
    std::ranges::replace(s, ',', '.');
    std::istringstream iss(s);
    iss.imbue(std::locale::classic());
    double parsed = 0.0;
    if (!(iss >> parsed)) {
        return false;
    }
    char extra = 0;
    if (iss >> extra) {
        return false;
    }
    out = parsed;
    return true;
}

int parseIntOrDefault(const std::string& raw, int fallback = 0) {
    int val = fallback;
    (void)tryParseInt(raw, val);
    return val;
}

double parseDoubleOrDefault(const std::string& raw, double fallback = 0.0) {
    double val = fallback;
    (void)tryParseDouble(raw, val);
    return val;
}

struct QualityScanState {
    bool hasCutFlowers = false;
    bool hasDriedFlowers = false;
    bool hasPottedOrBonsai = false;
    bool draftHasCare = false;
    bool draftHasWrap = false;
    int maxPossibleBouquets = std::numeric_limits<int>::max();
    std::string bottleneckTitle;
    std::string bottleneckSku;
};

void classifyQualityComponent(const ProductItem& item,
                              int qtyPerBouquet,
                              QualityScanState& state,
                              BouquetQualityReport& report) {
    const int possibleForThis = item.getStock() / qtyPerBouquet;
    if (possibleForThis < state.maxPossibleBouquets) {
        state.maxPossibleBouquets = possibleForThis;
        state.bottleneckTitle = item.getTitle();
        state.bottleneckSku = item.getSku();
    }

    if (const auto* plant = dynamic_cast<const Plant*>(&item)) {
        if (plant->getPlantType() == PlantType::CUT_FLOWER) {
            state.hasCutFlowers = true;
        } else if (plant->getPlantType() == PlantType::DRIED_STABILIZED) {
            state.hasDriedFlowers = true;
        } else {
            state.hasPottedOrBonsai = true;
        }
        report.totalStems += qtyPerBouquet;
        return;
    }

    if (item.getCategory() == SupplyCategory::CARE_AND_SOIL) {
        state.draftHasCare = true;
    } else if (item.getCategory() == SupplyCategory::PACKAGING_AND_RIBBONS) {
        state.draftHasWrap = true;
    }
}

std::vector<SupplyCategory> parseSupplierCategories(const std::string& rawCategories) {
    std::vector<SupplyCategory> cats;
    for (const auto& catTok : splitLine(rawCategories, ',')) {
        int catVal = 0;
        if (tryParseInt(catTok, catVal) && catVal >= 0 && catVal <= kMaxCategoryIndex) {
            cats.push_back(static_cast<SupplyCategory>(catVal));
        }
    }
    if (cats.empty()) {
        cats.push_back(SupplyCategory::CUT_FLOWERS);
    }
    return cats;
}

bool parseSupplierOfferedItem(const std::string& itemTok, SupplierCatalogItem& outItem) {
    const auto f = splitLine(itemTok, '^');
    if (f.size() < 13) {
        return false;
    }
    int catV = 0;
    int isPlantV = 0;
    int ptV = 0;
    int atV = 0;
    double priceV = 0.0;
    double heightV = 0.0;
    if (!tryParseInt(f[2], catV) || !tryParseDouble(f[3], priceV) ||
        !tryParseInt(f[4], isPlantV) || !tryParseInt(f[5], ptV) ||
        !tryParseDouble(f[8], heightV) || !tryParseInt(f[10], atV)) {
        return false;
    }
    outItem = SupplierCatalogItem{
        f[0], f[1], static_cast<SupplyCategory>(catV), priceV,
        isPlantV != 0, static_cast<PlantType>(ptV),
        f[6], f[7], heightV, f[9],
        static_cast<AccessoryType>(atV), f[11], f[12],
        f.size() >= 14 ? f[13] : std::string{}};
    return true;
}

std::vector<FlowerItem> parseArrangementComponents(const std::string& rawComponents) {
    std::vector<FlowerItem> comps;
    if (rawComponents.empty()) {
        return comps;
    }
    for (const auto& cTok : splitLine(rawComponents, '|')) {
        const auto cf = splitLine(cTok, '^');
        double hV = 0.0;
        double pV = 0.0;
        int qV = 0;
        if (cf.size() >= 6 && tryParseDouble(cf[3], hV) && tryParseInt(cf[4], qV) && tryParseDouble(cf[5], pV)) {
            comps.push_back(FlowerItem{cf[0], cf[1], cf[2], hV, qV, pV});
        }
    }
    return comps;
}

std::unique_ptr<ProductItem> parseCatalogRecord(const std::vector<std::string>& parts) {
    if (parts.size() < 6) {
        return nullptr;
    }
    double price = 0.0;
    int stock = 0;
    int catInt = 0;
    if (!tryParseDouble(parts[3], price) || !tryParseInt(parts[4], stock) || !tryParseInt(parts[5], catInt)) {
        return nullptr;
    }
    const std::string& tag = parts[0];
    const auto category = static_cast<SupplyCategory>(catInt);
    const bool hasImageCol =
        (tag == "PLANT" && parts.size() >= 12) ||
        (tag == "ACCESSORY" && parts.size() >= 10) ||
        (tag == "ARRANGEMENT" && parts.size() >= 9);
    const std::string imgPath = hasImageCol ? parts[6] : std::string{};
    const size_t off = hasImageCol ? 1 : 0;

    if (tag == "PLANT" && parts.size() >= 11 + off) {
        return std::make_unique<Plant>(
            parts[1], parts[2], price, stock, category,
            static_cast<PlantType>(parseIntOrDefault(parts[6 + off])),
            parts[7 + off], parts[8 + off],
            parseDoubleOrDefault(parts[9 + off]),
            parts[10 + off], imgPath);
    }
    if (tag == "ACCESSORY" && parts.size() >= 9 + off) {
        return std::make_unique<Accessory>(
            parts[1], parts[2], price, stock, category,
            static_cast<AccessoryType>(parseIntOrDefault(parts[6 + off])),
            parts[7 + off], parts[8 + off], imgPath);
    }
    if (tag == "ARRANGEMENT" && parts.size() >= 8 + off) {
        auto comps = (parts.size() >= 9 + off) ? parseArrangementComponents(parts[8 + off]) : std::vector<FlowerItem>{};
        auto arr = std::make_unique<Arrangement>(
            parts[1], parts[2], stock, category, std::move(comps),
            parseDoubleOrDefault(parts[6 + off]), parts[7 + off], imgPath);
        if (arr->getComponents().empty() && price > 0.0) {
            arr->setPrice(price);
        }
        return arr;
    }
    return nullptr;
}

void appendStaffReportSection(std::ostringstream& out, const std::vector<Employee>& staff) {
    out << "1. ПЕРСОНАЛ САЛОНА (" << staff.size() << " чел.)\n"
        << "--------------------------------------------------------------------\n";
    for (const auto& emp : staff) {
        out << " - " << emp.getFullName() << " | Должность: " << emp.getPosition()
            << " | Смена: " << emp.getShift() << " | Тел.: " << emp.getPhone() << "\n";
    }
    out << "\n";
}

void appendCatalogReportSection(std::ostringstream& out, const std::vector<ProductItem*>& allItems) {
    int totalUnits = 0;
    double totalStockValue = 0.0;
    int lowStockCount = 0;

    out << "2. СКЛАДСКИЕ ОСТАТКИ И ОЦЕНКА АССОРТИМЕНТА (" << allItems.size() << " позиций)\n"
        << "--------------------------------------------------------------------\n";
    for (const auto* item : allItems) {
        const double lineVal = item->getPrice() * static_cast<double>(item->getStock());
        totalUnits += item->getStock();
        totalStockValue += lineVal;
        if (item->getStock() <= kLowStockThreshold) {
            ++lowStockCount;
        }
        out << " [" << item->getSku() << "] " << item->getTitle()
            << " (" << categoryNameRu(item->getCategory()) << ")\n"
            << "      Остаток: " << item->getStock() << " шт. | Цена: " << item->getPrice()
            << " BYN | Сумма: " << lineVal << " BYN"
            << (item->getStock() <= kLowStockThreshold ? "  [КРИТИЧЕСКИЙ ОСТАТОК]" : "") << "\n";
    }
    out << "Итого единиц на складе: " << totalUnits << " шт.\n"
        << "Общая розничная стоимость остатков: " << totalStockValue << " BYN\n"
        << "Позиций с критическим остатком (<= " << kLowStockThreshold << " шт.): " << lowStockCount << "\n\n";
}

void appendSuppliersReportSection(std::ostringstream& out, const std::vector<Supplier>& supplierList) {
    out << "3. РЕЕСТР ПОСТАВЩИКОВ (" << supplierList.size() << " контрагентов)\n"
        << "--------------------------------------------------------------------\n";
    for (const auto& sup : supplierList) {
        out << " * " << sup.getCompanyName() << " (" << sup.getRequisites() << ")\n"
            << "   Контакт: " << sup.getFullName() << ", тел.: " << sup.getPhone() << "\n"
            << "   Категории: ";
        const auto& cats = sup.getCategories();
        for (size_t i = 0; i < cats.size(); ++i) {
            if (i > 0) {
                out << ", ";
            }
            out << categoryNameRu(cats[i]);
        }
        out << " | Позиций в прайсе: " << sup.getOfferedItems().size() << "\n";
    }
    out << "\n";
}

void appendOrdersReportSection(std::ostringstream& out, const std::vector<Order>& orderList) {
    int activeOrders = 0;
    int cancelledOrders = 0;
    double activeRevenue = 0.0;
    double cancelledRevenue = 0.0;

    out << "4. СТАТИСТИКА ЗАКАЗОВ И ВЫРУЧКИ (всего заказов: " << orderList.size() << ")\n"
        << "--------------------------------------------------------------------\n";
    for (const auto& ord : orderList) {
        const double sum = ord.calculateTotal();
        if (ord.getStatus() == OrderStatus::CANCELLED) {
            ++cancelledOrders;
            cancelledRevenue += sum;
        } else {
            ++activeOrders;
            activeRevenue += sum;
        }
        out << " " << ord << "\n";
    }
    out << "Активных и выполненных заказов: " << activeOrders << " на сумму " << activeRevenue << " BYN\n"
        << "Отменённых заказов: " << cancelledOrders << " на сумму " << cancelledRevenue << " BYN\n\n";
}

void appendLogsReportSection(std::ostringstream& out, const std::vector<std::string>& logs) {
    out << "5. ПОСЛЕДНИЕ ОПЕРАЦИИ ИЗ ЖУРНАЛА СОБЫТИЙ (" << logs.size() << " записей)\n"
        << "--------------------------------------------------------------------\n";
    if (logs.empty()) {
        out << " (Записи в журнале пока отсутствуют)\n";
    } else {
        for (const auto& entry : logs) {
            out << " " << entry << "\n";
        }
    }
    out << "====================================================================\n";
}

} // namespace

void FlowerShopManager::setDataDirectory(const std::string& dirPath) {
    dataDirectory = dirPath;
    std::error_code ec;
    std::filesystem::create_directories(dataDirectory, ec);
}

const std::string& FlowerShopManager::getDataDirectory() const noexcept {
    return dataDirectory;
}

void FlowerShopManager::appendLog(const std::string& action, const std::string& details) const {
    std::error_code ec;
    std::filesystem::create_directories(dataDirectory, ec);
    std::ofstream logFile(dataDirectory + "/shop_log.txt", std::ios::app);
    if (!logFile.is_open()) {
        return;
    }
    logFile << '[' << currentTimestampString() << "] [" << sanitizeField(action) << "] "
            << sanitizeField(details) << '\n';
}

std::vector<std::string> FlowerShopManager::readLogs(size_t maxLines) const {
    std::vector<std::string> lines;
    std::ifstream logFile(dataDirectory + "/shop_log.txt");
    if (!logFile.is_open()) {
        return lines;
    }
    std::string line;
    while (std::getline(logFile, line)) {
        if (!line.empty()) {
            lines.push_back(line);
        }
    }
    if (lines.size() > maxLines) {
        lines.erase(lines.begin(), lines.begin() + static_cast<std::ptrdiff_t>(lines.size() - maxLines));
    }
    return lines;
}

void FlowerShopManager::addEmployee(const Employee& employee) {
    employees.add(employee);
}

const std::vector<Employee>& FlowerShopManager::getEmployees() const noexcept {
    return employees.getItems();
}

std::vector<Employee>& FlowerShopManager::getEmployeesMutable() noexcept {
    return employees.getItemsMutable();
}

const Employee* FlowerShopManager::findEmployeeByLogin(const std::string& login) const {
    return employees.findIf([&login](const Employee& emp) {
        return !emp.getLogin().empty() && emp.getLogin() == login;
    });
}

bool FlowerShopManager::updateEmployeeByLogin(const std::string& originalLogin, const Employee& updated) {
    Employee* target = employees.findIf([&originalLogin](const Employee& emp) {
        return emp.getLogin() == originalLogin;
    });
    if (target == nullptr) {
        return false;
    }
    if (!updated.getLogin().empty() && updated.getLogin() != originalLogin &&
        findEmployeeByLogin(updated.getLogin()) != nullptr) {
        throw ValidationException("Сотрудник с таким логином уже существует");
    }
    *target = updated;
    appendLog("СОТРУДНИК_ИЗМЕНЕН", updated.getFullName() + " (" + updated.getLogin() + ")");
    return true;
}

bool FlowerShopManager::removeEmployeeByLogin(const std::string& login) {
    const Employee* found = employees.findIf([&login](const Employee& emp) {
        return emp.getLogin() == login;
    });
    if (found == nullptr) {
        return false;
    }
    const std::string info = found->getFullName() + " (" + found->getLogin() + ")";
    employees.removeIf([&login](const Employee& emp) {
        return emp.getLogin() == login;
    });
    appendLog("СОТРУДНИК_УДАЛЕН", info);
    return true;
}

bool FlowerShopManager::ensureDefaultAdminExists() {
    for (const auto& emp : employees) {
        if (emp.getRole() == EmployeeRole::ADMIN && !emp.getLogin().empty()) {
            return false;
        }
    }
    if (!employees.empty()) {
        Employee& first = employees.front();
        first.setRole(EmployeeRole::ADMIN);
        if (first.getLogin().empty()) {
            first.setLogin("admin");
        }
        if (first.getPasswordHash().empty() || first.getPasswordSalt().empty()) {
            first.setPassword("admin");
        }
    } else {
        Employee adminEmp("Молчанов", "Роман", "Андреевич", "+375291000000",
                          "Администратор", "09:00-21:00", EmployeeRole::ADMIN,
                          "admin", "", "");
        adminEmp.setPassword("admin");
        employees.add(std::move(adminEmp));
    }
    return true;
}

void FlowerShopManager::addSupplier(const Supplier& supplier) {
    if (findSupplierByCompany(supplier.getCompanyName()) != nullptr) {
        throw ValidationException("Поставщик с таким названием компании уже существует");
    }
    suppliers.add(supplier);
    appendLog("ПОСТАВЩИК_ДОБАВЛЕН", supplier.getCompanyName() + " (" + supplier.getFullName() + ")");
}

bool FlowerShopManager::updateSupplier(const std::string& originalCompanyName, const Supplier& updatedSupplier) {
    Supplier* target = suppliers.findIf([&originalCompanyName](const Supplier& sup) {
        return sup.getCompanyName() == originalCompanyName;
    });
    if (target == nullptr) {
        return false;
    }
    if (originalCompanyName != updatedSupplier.getCompanyName() &&
        findSupplierByCompany(updatedSupplier.getCompanyName()) != nullptr) {
        throw ValidationException("Компания с новым названием уже существует");
    }
    *target = updatedSupplier;
    appendLog("ПОСТАВЩИК_ИЗМЕНЕН", originalCompanyName + " -> " + updatedSupplier.getCompanyName());
    return true;
}

bool FlowerShopManager::removeSupplierByCompany(const std::string& companyName) {
    if (suppliers.removeIf([&companyName](const Supplier& sup) {
            return sup.getCompanyName() == companyName;
        })) {
        appendLog("ПОСТАВЩИК_УДАЛЕН", companyName);
        return true;
    }
    return false;
}

const std::vector<Supplier>& FlowerShopManager::getSuppliers() const noexcept {
    return suppliers.getItems();
}

const Supplier* FlowerShopManager::findSupplierByCompany(const std::string& companyName) const {
    return suppliers.findIf([&companyName](const Supplier& sup) {
        return sup.getCompanyName() == companyName;
    });
}

void FlowerShopManager::processPurchaseFromSupplier(const std::string& supplierCompany,
                                                    const std::vector<PurchaseOrderLine>& lines) {
    const Supplier* supplier = findSupplierByCompany(supplierCompany);
    if (supplier == nullptr) {
        throw ValidationException("Поставщик не найден");
    }
    if (lines.empty()) {
        throw ValidationException("Добавьте хотя бы одну позицию в закупку");
    }

    for (const auto& line : lines) {
        if (line.quantity <= 0) {
            throw ValidationException("Количество товара в закупке должно быть больше нуля");
        }
        if (!supplier->canSupplySku(line.sku)) {
            throw ValidationException("Поставщик " + supplier->getCompanyName() + " не поставляет артикул " + line.sku);
        }
    }

    std::ostringstream summary;
    for (size_t i = 0; i < lines.size(); ++i) {
        const auto& line = lines[i];
        const SupplierCatalogItem* offered = supplier->findOfferedItem(line.sku);
        if (offered == nullptr) {
            continue;
        }
        if (ProductItem* existing = catalog.findBySku(offered->sku); existing != nullptr) {
            existing->updateStock(line.quantity);
        } else if (isPlantSupplyCategory(offered->category)) {
            catalog.addItem(std::make_unique<Plant>(
                offered->title, offered->sku, offered->suggestedRetailPrice, line.quantity,
                offered->category, offered->plantType, offered->variety, offered->originCountry,
                offered->heightCm, offered->careInfo, offered->imagePath));
        } else {
            catalog.addItem(std::make_unique<Accessory>(
                offered->title, offered->sku, offered->suggestedRetailPrice, line.quantity,
                offered->category, offered->accessoryType, offered->material, offered->dimensions,
                offered->imagePath));
        }
        if (i > 0) {
            summary << ", ";
        }
        summary << offered->title << " x" << line.quantity;
    }

    appendLog("ЗАКУПКА", supplierCompany + ": " + summary.str());
}

std::string FlowerShopManager::findSupplierHintForSku(const std::string& sku) const {
    for (const auto& sup : suppliers) {
        if (sup.canSupplySku(sku)) {
            return sup.getCompanyName();
        }
    }
    return {};
}

BouquetQualityReport FlowerShopManager::analyzeBouquetQuality(
    const std::vector<std::pair<std::string, int>>& flowerSkuQuantities,
    int bouquetQuantity) const {
    BouquetQualityReport report;
    if (flowerSkuQuantities.empty()) {
        report.tips.emplace_back("Добавьте цветы или сухоцветы в состав букета для проверки качества и совместимости.");
        return report;
    }

    QualityScanState state;
    for (const auto& [compSku, qtyPerBouquet] : flowerSkuQuantities) {
        if (qtyPerBouquet <= 0) {
            continue;
        }
        if (const ProductItem* item = catalog.findBySku(compSku); item != nullptr) {
            classifyQualityComponent(*item, qtyPerBouquet, state, report);
        }
    }

    if (report.totalStems > 0 && (report.totalStems % 2 == 0)) {
        report.isEvenCount = true;
        report.warnings.push_back(
            "Чётное количество стеблей (" + std::to_string(report.totalStems) + " шт.) — для букета рекомендуется нечётное.");
    }

    if (state.hasCutFlowers && state.hasDriedFlowers) {
        report.hasCareConflict = true;
        report.warnings.emplace_back("Конфликт ухода: срезанные цветы и сухоцветы несовместимы по влажности.");
    }
    if (state.hasCutFlowers && state.hasPottedOrBonsai) {
        report.hasCareConflict = true;
        report.warnings.emplace_back("Конфликт совместимости: горшечные растения и срезка требуют разного ухода.");
    }

    if (state.hasCutFlowers) {
        report.missingCare = !state.draftHasCare;
        report.missingWrap = !state.draftHasWrap;
        report.missingCareOrPackaging = report.missingCare || report.missingWrap;
        if (report.missingCare) {
            report.tips.emplace_back("Рекомендуется добавить подкормку Chrysal для продления свежести.");
        }
        if (report.missingWrap) {
            report.tips.emplace_back("Рекомендуется добавить флористическую упаковку или ленту.");
        }
    }

    if (state.maxPossibleBouquets != std::numeric_limits<int>::max()) {
        report.maxPossibleBouquets = state.maxPossibleBouquets;
        report.bottleneckTitle = state.bottleneckTitle;
    }

    if (bouquetQuantity > 0 && state.maxPossibleBouquets < bouquetQuantity && !state.bottleneckSku.empty()) {
        report.hasStockShortage = true;
        report.bottleneckSupplierHint = findSupplierHintForSku(state.bottleneckSku);
        std::string msg = "Нехватка остатка «" + state.bottleneckTitle + "»: максимум " +
                          std::to_string(state.maxPossibleBouquets) + " букет(ов).";
        if (!report.bottleneckSupplierHint.empty()) {
            msg += " Поставщик: «" + report.bottleneckSupplierHint + "».";
        }
        report.warnings.push_back(std::move(msg));
    }

    if (report.warnings.empty()) {
        report.tips.push_back(
            "Готово к сборке: нечётное число стеблей (" + std::to_string(report.totalStems) +
            " шт.), полная совместимость компонентов.");
    }

    return report;
}

void FlowerShopManager::assembleBouquet(const std::string& title,
                                        const std::string& sku,
                                        int bouquetQuantity,
                                        double laborCost,
                                        const std::string& style,
                                        const std::vector<std::pair<std::string, int>>& flowerSkuQuantities) {
    if (title.empty() || sku.empty() || bouquetQuantity <= 0 || laborCost < 0.0 || flowerSkuQuantities.empty()) {
        throw ValidationException("Проверьте параметры букета и состав компонентов");
    }
    if (catalog.findBySku(sku) != nullptr) {
        throw ValidationException("Позиция с артикулом " + sku + " уже существует в каталоге");
    }

    std::vector<FlowerItem> components;
    components.reserve(flowerSkuQuantities.size());

    for (const auto& [compSku, qtyPerBouquet] : flowerSkuQuantities) {
        if (qtyPerBouquet <= 0) {
            throw ValidationException("Количество цветка должно быть больше нуля");
        }
        ProductItem* item = catalog.findBySku(compSku);
        if (item == nullptr) {
            throw StockException("Компонент с артикулом " + compSku + " не найден");
        }
        if (item->getStock() < qtyPerBouquet * bouquetQuantity) {
            throw StockException("Недостаточно остатка для " + item->getTitle() + " (" + compSku + ")");
        }
        std::string variety;
        double heightCm = 0.0;
        if (const auto* plant = dynamic_cast<const Plant*>(item)) {
            variety = plant->getVariety();
            heightCm = plant->getHeightCm();
        }
        components.push_back(FlowerItem{
            item->getSku(), item->getTitle(), variety, heightCm, qtyPerBouquet, item->getPrice()});
    }

    for (const auto& [compSku, qtyPerBouquet] : flowerSkuQuantities) {
        if (ProductItem* item = catalog.findBySku(compSku); item != nullptr) {
            item->updateStock(-(qtyPerBouquet * bouquetQuantity));
        }
    }

    catalog.addItem(std::make_unique<Arrangement>(
        title, sku, bouquetQuantity, SupplyCategory::CUT_FLOWERS,
        std::move(components), laborCost, style));

    appendLog("СБОРКА_БУКЕТА", title + " [" + sku + "] x" + std::to_string(bouquetQuantity));
}

Catalog& FlowerShopManager::getCatalog() noexcept {
    return catalog;
}

const Catalog& FlowerShopManager::getCatalog() const noexcept {
    return catalog;
}

void FlowerShopManager::createOrder(int orderId,
                                    const Employee& employee,
                                    const Client& client,
                                    const std::string& executionDate,
                                    const std::string& deliveryTime,
                                    DeliveryMethod deliveryMethod,
                                    const std::vector<std::pair<std::string, int>>& skuQuantities) {
    if (executionDate.empty()) {
        throw ValidationException("Укажите дату заказа");
    }
    if (skuQuantities.empty()) {
        throw OrderException("Корзина пуста");
    }

    for (const auto& [sku, qty] : skuQuantities) {
        ProductItem* item = catalog.findBySku(sku);
        if (item == nullptr || qty <= 0) {
            throw ValidationException("Некорректная позиция заказа: " + sku);
        }
        if (item->getStock() < qty) {
            throw StockException("Недостаточно товара на складе для артикула " + sku);
        }
    }

    Order order(orderId, employee, client, executionDate, deliveryTime, deliveryMethod, OrderStatus::NEW);
    for (const auto& [sku, qty] : skuQuantities) {
        if (ProductItem* item = catalog.findBySku(sku); item != nullptr) {
            item->updateStock(-qty);
            order.addItem(*item, qty);
        }
    }

    appendLog("ЗАКАЗ_СОЗДАН", "№" + std::to_string(orderId) + " | Клиент: " + client.getFullName() +
              " | Флорист: " + employee.getFullName());
    orders.add(std::move(order));
}

const std::vector<Order>& FlowerShopManager::getOrders() const noexcept {
    return orders.getItems();
}

const Order* FlowerShopManager::findOrderById(int orderId) const {
    return orders.findIf([orderId](const Order& order) {
        return order.getOrderId() == orderId;
    });
}

int FlowerShopManager::getNextAvailableOrderId() const {
    int maxId = 0;
    for (const auto& order : orders) {
        maxId = std::max(maxId, order.getOrderId());
    }
    return maxId + 1;
}

void FlowerShopManager::completeOrder(int orderId) {
    Order* target = orders.findIf([orderId](const Order& order) {
        return order.getOrderId() == orderId;
    });
    if (target == nullptr) {
        throw OrderException("Заказ не найден");
    }
    if (target->getStatus() == OrderStatus::CANCELLED) {
        throw OrderException("Нельзя завершить отменённый заказ");
    }
    if (target->getStatus() == OrderStatus::COMPLETED) {
        throw OrderException("Заказ уже выполнен");
    }
    target->setStatus(OrderStatus::COMPLETED);
    appendLog("ЗАКАЗ_ВЫПОЛНЕН", "№" + std::to_string(orderId));
}

void FlowerShopManager::cancelOrder(int orderId) {
    Order* target = orders.findIf([orderId](const Order& order) {
        return order.getOrderId() == orderId;
    });
    if (target == nullptr) {
        throw OrderException("Заказ не найден");
    }
    if (target->getStatus() == OrderStatus::CANCELLED) {
        throw OrderException("Заказ уже отменен");
    }
    if (target->getStatus() == OrderStatus::COMPLETED) {
        throw OrderException("Нельзя отменить уже выполненный заказ");
    }
    for (const auto& line : target->getLines()) {
        if (ProductItem* item = catalog.findBySku(line.sku); item != nullptr) {
            item->updateStock(line.quantity);
        }
    }
    target->setStatus(OrderStatus::CANCELLED);
    appendLog("ЗАКАЗ_ОТМЕНЕН", "№" + std::to_string(orderId));
}

void FlowerShopManager::deleteOrder(int orderId) {
    Order* target = orders.findIf([orderId](const Order& order) {
        return order.getOrderId() == orderId;
    });
    if (target == nullptr) {
        throw OrderException("Заказ не найден");
    }
    if (target->getStatus() != OrderStatus::CANCELLED &&
        target->getStatus() != OrderStatus::COMPLETED) {
        for (const auto& line : target->getLines()) {
            if (ProductItem* item = catalog.findBySku(line.sku); item != nullptr) {
                item->updateStock(line.quantity);
            }
        }
    }
    orders.removeIf([orderId](const Order& order) {
        return order.getOrderId() == orderId;
    });
    appendLog("ЗАКАЗ_УДАЛЕН", "№" + std::to_string(orderId));
}

bool FlowerShopManager::setCatalogItemImagePath(const std::string& sku, const std::string& relativeImagePath) {
    ProductItem* item = catalog.findBySku(sku);
    if (item == nullptr) {
        return false;
    }
    item->setImagePath(relativeImagePath);
    appendLog("ФОТО_ТОВАРА", item->getTitle() + " [" + sku + "] -> " + relativeImagePath);
    return true;
}

bool FlowerShopManager::syncOfferedItemImagePath(const std::string& sku, const std::string& relativeImagePath) {
    bool updated = false;
    for (auto& sup : suppliers) {
        if (sup.setOfferedItemImagePath(sku, relativeImagePath)) {
            updated = true;
        }
    }
    return updated;
}

bool FlowerShopManager::setSupplierImagePath(const std::string& companyName, const std::string& relativeImagePath) {
    for (auto& sup : suppliers) {
        if (sup.getCompanyName() == companyName) {
            sup.setImagePath(relativeImagePath);
            appendLog("ФОТО_ПОСТАВЩИКА", companyName + " -> " + relativeImagePath);
            return true;
        }
    }
    return false;
}

bool FlowerShopManager::saveEmployeesFile(const std::string& directoryPath) const {
    std::ofstream empFile(directoryPath + "/employees.txt");
    if (!empFile.is_open()) {
        return false;
    }
    for (const auto& emp : employees) {
        const std::string roleStr = (emp.getRole() == EmployeeRole::ADMIN) ? "ADMIN" : "STAFF";
        empFile << sanitizeField(emp.getLastName()) << ';'
                << sanitizeField(emp.getFirstName()) << ';'
                << sanitizeField(emp.getMiddleName()) << ';'
                << sanitizeField(emp.getPhone()) << ';'
                << sanitizeField(emp.getPosition()) << ';'
                << sanitizeField(emp.getShift()) << ';'
                << sanitizeField(roleStr) << ';'
                << sanitizeField(emp.getLogin()) << ';'
                << sanitizeField(emp.getPasswordHash()) << ';'
                << sanitizeField(emp.getPasswordSalt()) << '\n';
    }
    return true;
}

bool FlowerShopManager::saveSuppliersFile(const std::string& directoryPath) const {
    std::ofstream supFile(directoryPath + "/suppliers.txt");
    if (!supFile.is_open()) {
        return false;
    }
    for (const auto& sup : suppliers) {
        std::ostringstream catsStream;
        const auto& cats = sup.getCategories();
        for (size_t i = 0; i < cats.size(); ++i) {
            if (i > 0) {
                catsStream << ',';
            }
            catsStream << static_cast<int>(cats[i]);
        }

        std::ostringstream itemsStream;
        const auto& offered = sup.getOfferedItems();
        for (size_t i = 0; i < offered.size(); ++i) {
            if (i > 0) {
                itemsStream << '|';
            }
            const auto& it = offered[i];
            itemsStream << sanitizeField(it.title) << '^'
                        << sanitizeField(it.sku) << '^'
                        << static_cast<int>(it.category) << '^'
                        << it.suggestedRetailPrice << '^'
                        << (it.isPlant ? 1 : 0) << '^'
                        << static_cast<int>(it.plantType) << '^'
                        << sanitizeField(it.variety) << '^'
                        << sanitizeField(it.originCountry) << '^'
                        << it.heightCm << '^'
                        << sanitizeField(it.careInfo) << '^'
                        << static_cast<int>(it.accessoryType) << '^'
                        << sanitizeField(it.material) << '^'
                        << sanitizeField(it.dimensions) << '^'
                        << sanitizeField(it.imagePath);
        }

        supFile << sanitizeField(sup.getLastName()) << ';'
                << sanitizeField(sup.getFirstName()) << ';'
                << sanitizeField(sup.getMiddleName()) << ';'
                << sanitizeField(sup.getPhone()) << ';'
                << sanitizeField(sup.getCompanyName()) << ';'
                << sanitizeField(sup.getRequisites()) << ';'
                << catsStream.str() << ';'
                << itemsStream.str() << ';'
                << sanitizeField(sup.getImagePath()) << '\n';
    }
    return true;
}

bool FlowerShopManager::saveCatalogFile(const std::string& directoryPath) const {
    std::ofstream catFile(directoryPath + "/catalog.txt");
    if (!catFile.is_open()) {
        return false;
    }
    for (const auto* item : catalog.getAllItems()) {
        catFile << item->getTypeTag() << ';'
                << sanitizeField(item->getTitle()) << ';'
                << sanitizeField(item->getSku()) << ';'
                << item->getPrice() << ';'
                << item->getStock() << ';'
                << static_cast<int>(item->getCategory()) << ';'
                << sanitizeField(item->getImagePath()) << ';';

        if (const auto* plant = dynamic_cast<const Plant*>(item)) {
            catFile << static_cast<int>(plant->getPlantType()) << ';'
                    << sanitizeField(plant->getVariety()) << ';'
                    << sanitizeField(plant->getOriginCountry()) << ';'
                    << plant->getHeightCm() << ';'
                    << sanitizeField(plant->getCareOrFreshnessInfo());
        } else if (const auto* accessory = dynamic_cast<const Accessory*>(item)) {
            catFile << static_cast<int>(accessory->getAccessoryType()) << ';'
                    << sanitizeField(accessory->getMaterialOrComposition()) << ';'
                    << sanitizeField(accessory->getDimensionsOrVolume());
        } else if (const auto* arr = dynamic_cast<const Arrangement*>(item)) {
            std::ostringstream compStream;
            const auto& comps = arr->getComponents();
            for (size_t i = 0; i < comps.size(); ++i) {
                if (i > 0) {
                    compStream << '|';
                }
                compStream << sanitizeField(comps[i].sku) << '^'
                           << sanitizeField(comps[i].name) << '^'
                           << sanitizeField(comps[i].variety) << '^'
                           << comps[i].stemLengthCm << '^'
                           << comps[i].quantity << '^'
                           << comps[i].purchasePrice;
            }
            catFile << arr->getLaborCost() << ';'
                    << sanitizeField(arr->getStyle()) << ';'
                    << compStream.str();
        }
        catFile << '\n';
    }
    return true;
}

bool FlowerShopManager::saveOrdersFile(const std::string& directoryPath) const {
    std::ofstream ordFile(directoryPath + "/orders.txt");
    if (!ordFile.is_open()) {
        return false;
    }
    for (const auto& ord : orders) {
        std::ostringstream linesStream;
        const auto& lines = ord.getLines();
        for (size_t i = 0; i < lines.size(); ++i) {
            if (i > 0) {
                linesStream << '|';
            }
            linesStream << sanitizeField(lines[i].sku) << '^'
                        << sanitizeField(lines[i].title) << '^'
                        << lines[i].unitPrice << '^'
                        << lines[i].quantity;
        }

        ordFile << ord.getOrderId() << ';'
                << sanitizeField(ord.getEmployee().getLastName()) << ';'
                << sanitizeField(ord.getEmployee().getFirstName()) << ';'
                << sanitizeField(ord.getEmployee().getMiddleName()) << ';'
                << sanitizeField(ord.getEmployee().getPhone()) << ';'
                << sanitizeField(ord.getEmployee().getPosition()) << ';'
                << sanitizeField(ord.getEmployee().getShift()) << ';'
                << sanitizeField(ord.getClient().getLastName()) << ';'
                << sanitizeField(ord.getClient().getFirstName()) << ';'
                << sanitizeField(ord.getClient().getMiddleName()) << ';'
                << sanitizeField(ord.getClient().getPhone()) << ';'
                << sanitizeField(ord.getClient().getDeliveryAddress()) << ';'
                << sanitizeField(ord.getExecutionDate()) << ';'
                << sanitizeField(ord.getDeliveryTime()) << ';'
                << static_cast<int>(ord.getDeliveryMethod()) << ';'
                << static_cast<int>(ord.getStatus()) << ';'
                << linesStream.str() << '\n';
    }
    return true;
}

bool FlowerShopManager::saveToFile(const std::string& directoryPath) const {
    std::error_code ec;
    std::filesystem::create_directories(directoryPath, ec);
    if (!saveEmployeesFile(directoryPath) ||
        !saveSuppliersFile(directoryPath) ||
        !saveCatalogFile(directoryPath) ||
        !saveOrdersFile(directoryPath)) {
        return false;
    }

    appendLog("СОХРАНЕНИЕ_ДАННЫХ", "Каталог: " + std::to_string(catalog.getAllItems().size()) +
              " поз., поставщиков: " + std::to_string(suppliers.size()) +
              ", заказов: " + std::to_string(orders.size()) + " [" + directoryPath + "]");
    return true;
}

bool FlowerShopManager::loadEmployeesFile(const std::string& directoryPath) {
    std::ifstream empFile(directoryPath + "/employees.txt");
    if (!empFile.is_open()) {
        return false;
    }
    employees.clear();
    bool loadedLegacyFormat = false;
    std::string line;
    while (std::getline(empFile, line)) {
        if (trimField(line).empty()) {
            continue;
        }
        const auto parts = splitLine(line, ';');
        if (parts.size() >= 10) {
            const EmployeeRole r = (parts[6] == "ADMIN") ? EmployeeRole::ADMIN : EmployeeRole::STAFF;
            employees.emplace(parts[0], parts[1], parts[2], parts[3], parts[4], parts[5],
                              r, parts[7], parts[8], parts[9]);
        } else if (parts.size() >= 6) {
            loadedLegacyFormat = true;
            employees.emplace(parts[0], parts[1], parts[2], parts[3], parts[4], parts[5],
                              EmployeeRole::STAFF, "", "", "");
        }
    }
    if (loadedLegacyFormat) {
        (void)ensureDefaultAdminExists();
    }
    return true;
}

bool FlowerShopManager::loadSuppliersFile(const std::string& directoryPath) {
    std::ifstream supFile(directoryPath + "/suppliers.txt");
    if (!supFile.is_open()) {
        return false;
    }
    suppliers.clear();
    std::string line;
    while (std::getline(supFile, line)) {
        const auto parts = splitLine(line, ';');
        if (parts.size() < 7) {
            continue;
        }
        auto cats = parseSupplierCategories(parts[6]);
        std::vector<SupplierCatalogItem> offered;
        if (parts.size() >= 8 && !parts[7].empty()) {
            for (const auto& itemTok : splitLine(parts[7], '|')) {
                SupplierCatalogItem parsedItem;
                if (parseSupplierOfferedItem(itemTok, parsedItem)) {
                    offered.push_back(std::move(parsedItem));
                } else {
                    appendLog("PARSE_ERROR", "suppliers.txt item: " + itemTok);
                }
            }
        }
        suppliers.emplace(
            parts[0], parts[1], parts[2], parts[3], parts[4], parts[5],
            std::move(cats), std::move(offered),
            parts.size() >= 9 ? parts[8] : std::string{});
    }
    return true;
}

bool FlowerShopManager::loadCatalogFile(const std::string& directoryPath) {
    std::ifstream catFile(directoryPath + "/catalog.txt");
    if (!catFile.is_open()) {
        return false;
    }
    catalog.clear();
    std::string line;
    while (std::getline(catFile, line)) {
        if (trimField(line).empty()) {
            continue;
        }
        auto item = parseCatalogRecord(splitLine(line, ';'));
        if (item != nullptr) {
            catalog.addItem(std::move(item));
        } else {
            appendLog("PARSE_ERROR", "catalog.txt: " + line);
        }
    }
    return true;
}

bool FlowerShopManager::loadOrdersFile(const std::string& directoryPath) {
    std::ifstream ordFile(directoryPath + "/orders.txt");
    if (!ordFile.is_open()) {
        return false;
    }
    orders.clear();
    std::string line;
    while (std::getline(ordFile, line)) {
        if (trimField(line).empty()) {
            continue;
        }
        const auto parts = splitLine(line, ';');
        if (parts.size() < 17) {
            continue;
        }
        int orderId = 0;
        int methodInt = 0;
        int statusInt = 0;
        if (!tryParseInt(parts[0], orderId) ||
            !tryParseInt(parts[14], methodInt) ||
            !tryParseInt(parts[15], statusInt) ||
            orderId <= 0 || methodInt < 0 || methodInt > kMaxDeliveryMethodIndex ||
            statusInt < 0 || statusInt > kMaxOrderStatusIndex) {
            appendLog("PARSE_ERROR", "orders.txt: " + line);
            continue;
        }
        Employee emp(parts[1], parts[2], parts[3], parts[4], parts[5], parts[6]);
        Client client(parts[7], parts[8], parts[9], parts[10], parts[11]);
        Order ord(orderId, std::move(emp), std::move(client), parts[12], parts[13],
                  static_cast<DeliveryMethod>(methodInt), static_cast<OrderStatus>(statusInt));

        if (!parts[16].empty()) {
            for (const auto& lTok : splitLine(parts[16], '|')) {
                const auto lf = splitLine(lTok, '^');
                double unitP = 0.0;
                int qtyV = 0;
                if (lf.size() >= 4 && tryParseDouble(lf[2], unitP) && tryParseInt(lf[3], qtyV) && qtyV > 0) {
                    ord.addOrderLine(OrderLine{lf[0], lf[1], unitP, qtyV});
                }
            }
        }
        orders.add(std::move(ord));
    }
    return true;
}

bool FlowerShopManager::loadFromFile(const std::string& directoryPath) {
    const bool loadedEmp = loadEmployeesFile(directoryPath);
    const bool loadedSup = loadSuppliersFile(directoryPath);
    const bool loadedCat = loadCatalogFile(directoryPath);
    const bool loadedOrd = loadOrdersFile(directoryPath);
    const bool anyLoaded = loadedEmp || loadedSup || loadedCat || loadedOrd;
    if (anyLoaded) {
        appendLog("ЗАГРУЗКА_ДАННЫХ", "Загружено из [" + directoryPath + "]");
    }
    return anyLoaded;
}

std::string FlowerShopManager::buildSummaryReportText() const {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(2)
        << "====================================================================\n"
        << "     СВОДНЫЙ ОТЧЁТ О РАБОТЕ ЦВЕТОЧНОГО МАГАЗИНА\n"
        << "     Дата формирования: " << currentTimestampString() << "\n"
        << "====================================================================\n\n";

    appendStaffReportSection(out, employees.getItems());
    appendCatalogReportSection(out, catalog.getAllItems());
    appendSuppliersReportSection(out, suppliers.getItems());
    appendOrdersReportSection(out, orders.getItems());
    appendLogsReportSection(out, readLogs(kReportLogEntriesCount));
    return out.str();
}

bool FlowerShopManager::generateReportToFile(const std::string& filePath) const {
    const std::filesystem::path p(filePath);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }
    std::ofstream reportFile(filePath);
    if (!reportFile.is_open()) {
        return false;
    }
    reportFile << buildSummaryReportText();
    appendLog("ОТЧЁТ_СФОРМИРОВАН", filePath);
    return true;
}
