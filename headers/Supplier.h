#ifndef SUPPLIER_H
#define SUPPLIER_H

#include "Enums.h"
#include "Person.h"
#include <string>
#include <vector>

struct SupplierCatalogItem {
    std::string title;
    std::string sku;
    SupplyCategory category;
    double suggestedRetailPrice = 0.0;
    bool isPlant = true;
    PlantType plantType = PlantType::CUT_FLOWER;
    std::string variety;
    std::string originCountry;
    double heightCm = 0.0;
    std::string careInfo;
    AccessoryType accessoryType = AccessoryType::VASE;
    std::string material;
    std::string dimensions;
    std::string imagePath;
};

class Supplier : public Person {
private:
    std::string companyName;
    std::string requisites;
    std::vector<SupplyCategory> categories;
    std::vector<SupplierCatalogItem> offeredItems;
    std::string imagePath;

public:
    Supplier(std::string lastName,
             std::string firstName,
             std::string middleName,
             std::string phone,
             std::string companyName,
             std::string requisites,
             std::vector<SupplyCategory> categories,
             std::vector<SupplierCatalogItem> offeredItems = {},
             std::string imagePath = {});

    [[nodiscard]] const std::string& getCompanyName() const;
    [[nodiscard]] const std::string& getRequisites() const;
    [[nodiscard]] const std::vector<SupplyCategory>& getCategories() const;
    [[nodiscard]] const std::vector<SupplierCatalogItem>& getOfferedItems() const;
    [[nodiscard]] const std::string& getImagePath() const;

    void setCompanyName(std::string newCompany);
    void setRequisites(std::string newRequisites);
    void setCategories(std::vector<SupplyCategory> newCategories);
    void setOfferedItems(std::vector<SupplierCatalogItem> newOfferedItems);
    void addOfferedItem(const SupplierCatalogItem& item);
    bool setOfferedItemImagePath(const std::string& sku, const std::string& newImagePath);
    void setImagePath(std::string newImagePath);

    [[nodiscard]] bool canSupplyCategory(SupplyCategory targetCategory) const;
    [[nodiscard]] bool canSupplySku(const std::string& sku) const;
    [[nodiscard]] const SupplierCatalogItem* findOfferedItem(const std::string& sku) const;
    [[nodiscard]] std::string getSupplierInfo() const;
};

#endif
