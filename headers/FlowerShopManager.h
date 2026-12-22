#ifndef FLOWERSHOPMANAGER_H
#define FLOWERSHOPMANAGER_H

#include "Catalog.h"
#include "Employee.h"
#include "FlowerItem.h"
#include "Order.h"
#include "Repository.h"
#include "Supplier.h"
#include <string>
#include <vector>

struct PurchaseOrderLine {
    std::string sku;
    int quantity = 0;
};

struct BouquetQualityReport {
    int totalStems = 0;
    bool isEvenCount = false;
    bool hasCareConflict = false;
    bool missingCare = false;
    bool missingWrap = false;
    bool missingCareOrPackaging = false;
    bool hasStockShortage = false;
    int maxPossibleBouquets = 0;
    std::string bottleneckTitle;
    std::string bottleneckSupplierHint;
    std::vector<std::string> warnings;
    std::vector<std::string> tips;
};

class FlowerShopManager {
private:
    Repository<Employee> employees;
    Repository<Supplier> suppliers;
    Catalog catalog;
    Repository<Order> orders;
    std::string dataDirectory = "data";

    [[nodiscard]] bool saveEmployeesFile(const std::string& directoryPath) const;
    [[nodiscard]] bool saveSuppliersFile(const std::string& directoryPath) const;
    [[nodiscard]] bool saveCatalogFile(const std::string& directoryPath) const;
    [[nodiscard]] bool saveOrdersFile(const std::string& directoryPath) const;

    [[nodiscard]] bool loadEmployeesFile(const std::string& directoryPath);
    [[nodiscard]] bool loadSuppliersFile(const std::string& directoryPath);
    [[nodiscard]] bool loadCatalogFile(const std::string& directoryPath);
    [[nodiscard]] bool loadOrdersFile(const std::string& directoryPath);

    [[nodiscard]] std::string findSupplierHintForSku(const std::string& sku) const;

public:
    FlowerShopManager() = default;

    void setDataDirectory(const std::string& dirPath);
    [[nodiscard]] const std::string& getDataDirectory() const noexcept;
    void appendLog(const std::string& action, const std::string& details) const;
    [[nodiscard]] std::vector<std::string> readLogs(size_t maxLines = 150) const;

    void addEmployee(const Employee& employee);
    [[nodiscard]] const std::vector<Employee>& getEmployees() const noexcept;
    [[nodiscard]] std::vector<Employee>& getEmployeesMutable() noexcept;
    [[nodiscard]] const Employee* findEmployeeByLogin(const std::string& login) const;
    bool updateEmployeeByLogin(const std::string& originalLogin, const Employee& updated);
    bool removeEmployeeByLogin(const std::string& login);
    bool ensureDefaultAdminExists();

    void addSupplier(const Supplier& supplier);
    bool updateSupplier(const std::string& originalCompanyName, const Supplier& updatedSupplier);
    bool removeSupplierByCompany(const std::string& companyName);
    [[nodiscard]] const std::vector<Supplier>& getSuppliers() const noexcept;
    [[nodiscard]] const Supplier* findSupplierByCompany(const std::string& companyName) const;

    void processPurchaseFromSupplier(const std::string& supplierCompany,
                                     const std::vector<PurchaseOrderLine>& lines);

    [[nodiscard]] BouquetQualityReport analyzeBouquetQuality(
        const std::vector<std::pair<std::string, int>>& flowerSkuQuantities,
        int bouquetQuantity = 1) const;

    void assembleBouquet(const std::string& title,
                         const std::string& sku,
                         int bouquetQuantity,
                         double laborCost,
                         const std::string& style,
                         const std::vector<std::pair<std::string, int>>& flowerSkuQuantities);

    bool setCatalogItemImagePath(const std::string& sku, const std::string& relativeImagePath);
    bool syncOfferedItemImagePath(const std::string& sku, const std::string& relativeImagePath);
    bool setSupplierImagePath(const std::string& companyName, const std::string& relativeImagePath);

    Catalog& getCatalog() noexcept;
    [[nodiscard]] const Catalog& getCatalog() const noexcept;

    void createOrder(int orderId,
                     const Employee& employee,
                     const Client& client,
                     const std::string& executionDate,
                     const std::string& deliveryTime,
                     DeliveryMethod deliveryMethod,
                     const std::vector<std::pair<std::string, int>>& skuQuantities);
    [[nodiscard]] const std::vector<Order>& getOrders() const noexcept;
    [[nodiscard]] const Order* findOrderById(int orderId) const;
    [[nodiscard]] int getNextAvailableOrderId() const;
    void completeOrder(int orderId);
    void cancelOrder(int orderId);
    void deleteOrder(int orderId);

    [[nodiscard]] bool saveToFile(const std::string& directoryPath) const;
    [[nodiscard]] bool loadFromFile(const std::string& directoryPath);
    [[nodiscard]] std::string buildSummaryReportText() const;
    [[nodiscard]] bool generateReportToFile(const std::string& filePath) const;
};

#endif
