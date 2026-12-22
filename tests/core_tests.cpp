#include "Accessory.h"
#include "Arrangement.h"
#include "Catalog.h"
#include "Client.h"
#include "Employee.h"
#include "FlowerShopManager.h"
#include "Order.h"
#include "Plant.h"
#include "QrGenerator.h"
#include "Repository.h"
#include "Supplier.h"
#include "exceptions/OrderException.h"
#include "exceptions/ShopException.h"
#include "exceptions/StockException.h"
#include "exceptions/ValidationException.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;

namespace {

int failures = 0;

void expect(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++failures;
    }
}

template <typename Ex, typename Fn>
void expectThrows(Fn&& fn, const std::string& msg) {
    try {
        fn();
        std::cerr << "[FAIL] Expected exception not thrown: " << msg << "\n";
        ++failures;
    } catch (const Ex&) {
        // Expected exception type caught.
    } catch (const std::exception& ex) {
        std::cerr << "[FAIL] Wrong exception for " << msg << ": " << ex.what() << "\n";
        ++failures;
    }
}

using QrGrid = std::vector<std::vector<bool>>;

bool verifyFinderPattern(const QrGrid& m, int topRow, int leftCol) {
    for (int dr = 0; dr < 7; ++dr) {
        for (int dc = 0; dc < 7; ++dc) {
            const bool outer = (dr == 0 || dr == 6 || dc == 0 || dc == 6);
            const bool center = (dr >= 2 && dr <= 4 && dc >= 2 && dc <= 4);
            const bool expected = outer || center;
            if (m[topRow + dr][leftCol + dc] != expected) return false;
        }
    }
    return true;
}

bool verifyAlignmentPattern(const QrGrid& m, int centerRow, int centerCol) {
    for (int dr = -2; dr <= 2; ++dr) {
        for (int dc = -2; dc <= 2; ++dc) {
            const int dist = std::max(std::abs(dr), std::abs(dc));
            const bool expected = (dist == 0 || dist == 2);
            if (m[centerRow + dr][centerCol + dc] != expected) return false;
        }
    }
    return true;
}

void testPolymorphismAndOperators() {
    Plant rose("Роза Эквадор", "FL-001", 8.5, 10, SupplyCategory::CUT_FLOWERS,
               PlantType::CUT_FLOWER, "Explorer", "Эквадор", 70.0, "+5°C", "images/FL-001.jpg");
    Plant roseSameSku("Роза копия", "FL-001", 9.0, 5, SupplyCategory::CUT_FLOWERS,
                      PlantType::CUT_FLOWER, "Explorer", "Эквадор", 70.0, "+5°C");
    Accessory vase("Ваза", "AC-101", 32.0, 4, SupplyCategory::POTS_AND_VASES,
                   AccessoryType::VASE, "Стекло", "25x12");

    expect(rose == roseSameSku, "ProductItem::operator== compares by SKU");
    expect(!(rose == vase), "ProductItem::operator== differs for different SKU");

    std::ostringstream oss;
    oss << rose;
    expect(oss.str().find("FL-001") != std::string::npos && oss.str().find("PLANT") != std::string::npos,
           "ProductItem::operator<< formats SKU and type tag");

    Arrangement arr("Весенний", "BQ-001", 2, SupplyCategory::CUT_FLOWERS,
                    {FlowerItem{"FL-001", "Роза Эквадор", "Explorer", 70.0, 5, 8.5}},
                    12.0, "Авторский");
    expect(std::abs(arr.getPrice() - (5 * 8.5 + 12.0)) < 1e-6, "Arrangement::getPrice equals components + labor");
    expect(arr.getTypeTag() == "ARRANGEMENT", "Arrangement::getTypeTag");

    Arrangement restoredEmpty("Архивный", "BQ-099", 1, SupplyCategory::CUT_FLOWERS, {}, 0.0, "Классика");
    restoredEmpty.setPrice(75.0);
    expect(std::abs(restoredEmpty.getPrice() - 75.0) < 1e-6,
           "Arrangement::getPrice preserves restored price when components empty");
}

void testRepositoryAndCatalog() {
    Repository<int> repo;
    repo.add(10);
    repo.emplace(20);
    repo.add(30);
    expect(repo.size() == 3 && !repo.empty() && repo.front() == 10, "Repository basic ops");
    auto* found = repo.findIf([](int x) { return x == 20; });
    expect(found != nullptr && *found == 20, "Repository::findIf");
    auto filtered = repo.filter([](int x) { return x >= 20; });
    expect(filtered.size() == 2, "Repository::filter");
    expect(repo.removeIf([](int x) { return x == 20; }) && repo.size() == 2, "Repository::removeIf");

    Catalog catalog;
    catalog.addItem(std::make_unique<Plant>(
        "Роза", "FL-001", 8.0, 12, SupplyCategory::CUT_FLOWERS,
        PlantType::CUT_FLOWER, "Explorer", "Эквадор", 70.0, "+5°C"));
    catalog.addItem(std::make_unique<Accessory>(
        "Ваза", "AC-101", 30.0, 3, SupplyCategory::POTS_AND_VASES,
        AccessoryType::VASE, "Стекло", "25 см"));
    expect(catalog.getAllItems().size() == 2, "Catalog stores polymorphic items");
    expect(catalog.findByCategory(SupplyCategory::CUT_FLOWERS).size() == 1, "Catalog::findByCategory");
    expectThrows<StockException>([&] { catalog.updateStock("FL-001", -13); }, "Catalog prevents negative stock");
}

void testSupplierPurchaseAndBouquetWorkflow() {
    FlowerShopManager mgr;
    Supplier sup("Иванов", "Иван", "Иванович", "+375291112233", "РозаОпт", "УНП 191234567",
                 {SupplyCategory::CUT_FLOWERS, SupplyCategory::CARE_AND_SOIL, SupplyCategory::PACKAGING_AND_RIBBONS},
                 {
                     SupplierCatalogItem{"Роза Juliet", "FL-004", SupplyCategory::CUT_FLOWERS, 11.0, true,
                                         PlantType::CUT_FLOWER, "Juliet", "Эквадор", 65.0, "+5°C",
                                         AccessoryType::VASE, "", "", "images/FL-004.jpg"},
                     SupplierCatalogItem{"Лагурус", "DR-201", SupplyCategory::DRIED_FLOWERS, 7.5, true,
                                         PlantType::DRIED_STABILIZED, "Ovatus", "Испания", 45.0, "Сухое место",
                                         AccessoryType::VASE, "", "", ""},
                     SupplierCatalogItem{"Подкормка Chrysal", "AC-104", SupplyCategory::CARE_AND_SOIL, 2.0, false,
                                         PlantType::CUT_FLOWER, "", "", 0.0, "",
                                         AccessoryType::FERTILIZER_PRESERVATIVE, "Комплекс", "10 г", ""},
                     SupplierCatalogItem{"Крафт-бумага", "AC-103", SupplyCategory::PACKAGING_AND_RIBBONS, 3.2, false,
                                         PlantType::CUT_FLOWER, "", "", 0.0, "",
                                         AccessoryType::RIBBON_PACKAGING, "Крафт", "60x60", ""}
                 });
    mgr.addSupplier(sup);

    mgr.processPurchaseFromSupplier("РозаОпт", {
        PurchaseOrderLine{"FL-004", 10},
        PurchaseOrderLine{"DR-201", 4},
        PurchaseOrderLine{"AC-104", 5},
        PurchaseOrderLine{"AC-103", 5}
    });

    const ProductItem* purchasedRose = mgr.getCatalog().findBySku("FL-004");
    expect(purchasedRose != nullptr && purchasedRose->getStock() == 10, "Purchase adds new item to catalog");
    expect(purchasedRose != nullptr && purchasedRose->getImagePath() == "images/FL-004.jpg",
           "Purchase preserves SupplierCatalogItem imagePath");

    // Quality check: even stems + cut/dried conflict + missing care/wrap + stock shortage check
    const auto badReport = mgr.analyzeBouquetQuality({{"FL-004", 4}, {"DR-201", 2}}, 3);
    expect(badReport.isEvenCount, "Quality report detects even stems");
    expect(badReport.hasCareConflict, "Quality report detects cut + dried care conflict");
    expect(badReport.missingCare && badReport.missingWrap, "Quality report detects missing care & wrap");
    expect(badReport.hasStockShortage && badReport.maxPossibleBouquets == 2,
           "Quality report detects stock shortage & max possible bouquets");
    expect(!badReport.bottleneckTitle.empty(), "Quality report identifies bottleneck component");

    // Quality check: clean odd stems with care & wrap
    const auto goodReport = mgr.analyzeBouquetQuality({{"FL-004", 5}, {"AC-104", 1}, {"AC-103", 1}}, 1);
    expect(!goodReport.isEvenCount && !goodReport.hasCareConflict &&
               !goodReport.hasStockShortage && goodReport.warnings.empty(),
           "Quality report passes valid bouquet");

    // Atomic failure check: requesting too many stems does not deduct partial stock
    expectThrows<StockException>([&] {
        mgr.assembleBouquet("Слишком большой", "BQ-FAIL", 1, 10.0, "Люкс",
                            {{"AC-104", 1}, {"FL-004", 99}});
    }, "assembleBouquet throws StockException on insufficient stock");
    expect(mgr.getCatalog().findBySku("AC-104")->getStock() == 5,
           "Failed assembleBouquet does not mutate prior component stock");

    // Successful assembly
    mgr.assembleBouquet("Нежный рассвет", "BQ-001", 1, 12.0, "Авторский",
                        {{"FL-004", 5}, {"AC-104", 1}, {"AC-103", 1}});
    expect(mgr.getCatalog().findBySku("FL-004")->getStock() == 5, "assembleBouquet deducts stems");
    const ProductItem* bq = mgr.getCatalog().findBySku("BQ-001");
    expect(bq != nullptr && std::abs(bq->getPrice() - (5 * 11.0 + 2.0 + 3.2 + 12.0)) < 1e-6,
           "assembleBouquet computes Arrangement price");

    // Duplicate SKU rejection
    expectThrows<ValidationException>([&] {
        mgr.assembleBouquet("Дубликат", "BQ-001", 1, 10.0, "Классика", {{"FL-004", 3}});
    }, "assembleBouquet rejects duplicate SKU");
}

void testOrdersLifecycle() {
    FlowerShopManager mgr;
    mgr.getCatalog().addItem(std::make_unique<Accessory>(
        "Ваза", "AC-101", 32.0, 5, SupplyCategory::POTS_AND_VASES,
        AccessoryType::VASE, "Стекло", "25 см"));

    Employee emp("Смирнова", "Анна", "Олеговна", "+375291112233", "Флорист", "09:00-21:00",
                 EmployeeRole::ADMIN, "admin", "", "");
    Client client("Петров", "Сергей", "Иванович", "+375293334455", "пр. Независимости, 58");

    mgr.createOrder(1, emp, client, "2026-12-25", "16:00", DeliveryMethod::DELIVERY, {{"AC-101", 2}});
    expect(mgr.getCatalog().findBySku("AC-101")->getStock() == 3, "createOrder deducts stock");
    expect(mgr.getOrders().size() == 1, "Order added");
    expect(mgr.findOrderById(1) != nullptr && mgr.findOrderById(999) == nullptr, "findOrderById locates order");
    expect(mgr.getOrders().front() == mgr.getOrders().front(), "Order::operator== works");

    std::ostringstream oss;
    oss << mgr.getOrders().front();
    expect(oss.str().find("Заказ №1") != std::string::npos, "Order::operator<< formats summary");

    mgr.cancelOrder(1);
    expect(mgr.getCatalog().findBySku("AC-101")->getStock() == 5, "cancelOrder restores stock");
    expectThrows<OrderException>([&] { mgr.cancelOrder(1); }, "Cannot cancel already cancelled order");
    expectThrows<OrderException>([&] { mgr.completeOrder(1); }, "Cannot complete cancelled order");

    mgr.createOrder(2, emp, client, "2026-12-26", "14:00", DeliveryMethod::PICKUP, {{"AC-101", 1}});
    mgr.completeOrder(2);
    expect(mgr.getOrders().back().getStatus() == OrderStatus::COMPLETED, "completeOrder updates status");
    expectThrows<OrderException>([&] { mgr.cancelOrder(2); }, "Cannot cancel completed order");

    // Deleting a completed order must not re-credit sold stock
    mgr.deleteOrder(2);
    expect(mgr.getCatalog().findBySku("AC-101")->getStock() == 4, "deleteOrder does not restock completed order");
}

void testQrGeneratorIsoCompliance() {
    // Version 1 short payload (21x21)
    QrGrid m1;
    expect(QrGenerator::encodeText("SKU:FL-001", m1), "Short payload encodes cleanly");
    const int n1 = static_cast<int>(m1.size());
    expect(n1 == 21, "Short payload produces QR Version 1 (21x21)");
    expect(verifyFinderPattern(m1, 0, 0) && verifyFinderPattern(m1, 0, 14) && verifyFinderPattern(m1, 14, 0),
           "QR Version 1 has valid finder patterns");
    expect(m1[n1 - 8][8], "QR Version 1 sets mandatory ISO dark module at (size-8, 8)");

    // Version 5+ multi-alignment UTF-8 care tag payload
    const std::string utf8CarePayload =
        "SKU:BQ-001 | Нежный рассвет | 72.20 BYN | Уход: свежая вода +5°C, подрезать стебли под углом 45°";
    QrGrid mLong;
    expect(QrGenerator::encodeText(utf8CarePayload, mLong), "UTF-8 Russian care label encodes cleanly");
    const int nLong = static_cast<int>(mLong.size());
    expect(nLong >= 37, "UTF-8 Russian care label selects appropriate QR version (>= 37x37)");
    expect(verifyFinderPattern(mLong, 0, 0) &&
               verifyFinderPattern(mLong, 0, nLong - 7) &&
               verifyFinderPattern(mLong, nLong - 7, 0),
           "Multi-version QR preserves all 3 finder patterns");
    expect(mLong[nLong - 8][8], "Multi-version QR preserves mandatory dark module");

    // Bottom-right alignment center is always (size-7, size-7) for Version >= 2
    expect(verifyAlignmentPattern(mLong, nLong - 7, nLong - 7),
           "Multi-version QR places bottom-right alignment pattern accurately");

    // Verify ISO format-info bit copy 1 and copy 2 symmetry
    bool formatCopiesMatch = true;
    for (int i = 0; i <= 5; ++i) {
        if (mLong[8][i] != mLong[nLong - 1 - i][8]) formatCopiesMatch = false;
    }
    if (mLong[8][7] != mLong[nLong - 7][8]) formatCopiesMatch = false;
    if (mLong[8][8] != mLong[8][nLong - 8]) formatCopiesMatch = false;
    if (mLong[7][8] != mLong[8][nLong - 7]) formatCopiesMatch = false;
    for (int i = 9; i < 15; ++i) {
        if (mLong[14 - i][8] != mLong[8][nLong - 15 + i]) formatCopiesMatch = false;
    }
    expect(formatCopiesMatch, "QR ISO/IEC 18004 format information copies 1 & 2 match identically");

    const QImage qrImg = QrGenerator::renderToImage(utf8CarePayload, 6, 4);
    expect(!qrImg.isNull() && qrImg.width() == (nLong + 8) * 6,
           "QrGenerator renders valid QImage with expected quiet zone dimensions");
}

void testAuthAndPersistence() {
    Employee emp("Ковалёва", "Мария", "Сергеевна", "+375296421830", "Флорист", "10:00-20:00",
                 EmployeeRole::STAFF, "maria", "", "");
    emp.setPassword("secret-pass");
    expect(emp.verifyPassword("secret-pass"), "Employee SHA-256 password verification succeeds");
    expect(!emp.verifyPassword("wrong-pass"), "Employee rejects wrong password");

    const fs::path tmpDir = fs::temp_directory_path() / "flower_shop_core_tests_data";
    std::error_code ec;
    fs::remove_all(tmpDir, ec);
    fs::create_directories(tmpDir, ec);

    FlowerShopManager saver;
    saver.setDataDirectory(tmpDir.string());
    saver.addEmployee(emp);
    saver.ensureDefaultAdminExists();
    saver.getCatalog().addItem(std::make_unique<Plant>(
        "Гипсофила", "FL-005", 5.5, 14, SupplyCategory::CUT_FLOWERS,
        PlantType::CUT_FLOWER, "Million Stars", "Нидерланды", 50.0, "+5°C", "images/FL-005.jpg"));
    Client c("Сидорова", "Ольга", "", "+375297778899", "Самовывоз (салон)");
    saver.createOrder(1, emp, c, "2026-12-28", "12:00", DeliveryMethod::PICKUP, {{"FL-005", 2}});
    expect(saver.saveToFile(tmpDir.string()), "saveToFile succeeds");

    // Inject CRLF + legacy 11-column row into employees.txt and corrupt line into orders.txt
    {
        std::ofstream empOut(tmpDir / "employees.txt", std::ios::app);
        empOut << "Тестов;Иван;;+375291234567;Флорист;09:00-18:00;STAFF;testov;abc;def;LEGACY-BADGE \r\n";
    }
    {
        std::ofstream ordOut(tmpDir / "orders.txt", std::ios::app);
        ordOut << "BROKEN_ID;a;b;c;d;e;f;g;h;i;j;k;2026-12-28;12:00;BAD;BAD;FL-005^x^1^1\r\n";
    }

    FlowerShopManager loader;
    loader.setDataDirectory(tmpDir.string());
    expect(loader.loadFromFile(tmpDir.string()), "loadFromFile survives malformed orders.txt line");
    expect(loader.findEmployeeByLogin("testov") != nullptr,
           "loadFromFile reads 10-column and legacy 11-column employee rows safely");
    expect(loader.getOrders().size() == 1, "Malformed order row skipped cleanly while valid order loads");

    fs::remove_all(tmpDir, ec);
}

} // namespace

int main() {
    testPolymorphismAndOperators();
    testRepositoryAndCatalog();
    testSupplierPurchaseAndBouquetWorkflow();
    testOrdersLifecycle();
    testQrGeneratorIsoCompliance();
    testAuthAndPersistence();

    if (failures == 0) {
        std::cout << "[PASS] All flower shop core unit tests passed.\n";
        return 0;
    }
    std::cerr << "[FAIL] " << failures << " assertion(s) failed.\n";
    return 1;
}
