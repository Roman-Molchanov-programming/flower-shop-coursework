#include "Supplier.h"
#include <algorithm>
#include <utility>

Supplier::Supplier(std::string lastName,
                   std::string firstName,
                   std::string middleName,
                   std::string phone,
                   std::string companyName,
                   std::string requisites,
                   std::vector<SupplyCategory> categories,
                   std::vector<SupplierCatalogItem> offeredItems,
                   std::string imagePath)
    : Person(std::move(lastName), std::move(firstName), std::move(middleName), std::move(phone)),
      companyName(std::move(companyName)),
      requisites(std::move(requisites)),
      categories(std::move(categories)),
      offeredItems(std::move(offeredItems)),
      imagePath(std::move(imagePath)) {
    if (this->categories.empty()) {
        this->categories.push_back(SupplyCategory::CUT_FLOWERS);
    }
}

const std::string& Supplier::getCompanyName() const {
    return companyName;
}

const std::string& Supplier::getRequisites() const {
    return requisites;
}

const std::vector<SupplyCategory>& Supplier::getCategories() const {
    return categories;
}

const std::vector<SupplierCatalogItem>& Supplier::getOfferedItems() const {
    return offeredItems;
}

const std::string& Supplier::getImagePath() const {
    return imagePath;
}

void Supplier::setCompanyName(std::string newCompany) {
    companyName = std::move(newCompany);
}

void Supplier::setRequisites(std::string newRequisites) {
    requisites = std::move(newRequisites);
}

void Supplier::setCategories(std::vector<SupplyCategory> newCategories) {
    categories = std::move(newCategories);
    if (categories.empty()) {
        categories.push_back(SupplyCategory::CUT_FLOWERS);
    }
}

void Supplier::setOfferedItems(std::vector<SupplierCatalogItem> newOfferedItems) {
    offeredItems = std::move(newOfferedItems);
}

void Supplier::addOfferedItem(const SupplierCatalogItem& item) {
    offeredItems.push_back(item);
}

bool Supplier::setOfferedItemImagePath(const std::string& sku, const std::string& newImagePath) {
    bool updated = false;
    for (auto& item : offeredItems) {
        if (item.sku == sku) {
            item.imagePath = newImagePath;
            updated = true;
        }
    }
    return updated;
}

void Supplier::setImagePath(std::string newImagePath) {
    imagePath = std::move(newImagePath);
}

bool Supplier::canSupplyCategory(SupplyCategory targetCategory) const {
    return std::find(categories.begin(), categories.end(), targetCategory) != categories.end();
}

bool Supplier::canSupplySku(const std::string& sku) const {
    return findOfferedItem(sku) != nullptr;
}

const SupplierCatalogItem* Supplier::findOfferedItem(const std::string& sku) const {
    auto it = std::find_if(offeredItems.begin(), offeredItems.end(), [&sku](const SupplierCatalogItem& item) {
        return item.sku == sku;
    });
    return it != offeredItems.end() ? &(*it) : nullptr;
}

std::string Supplier::getSupplierInfo() const {
    std::string catsStr;
    for (size_t i = 0; i < categories.size(); ++i) {
        if (i > 0) {
            catsStr += ", ";
        }
        catsStr += categoryNameRu(categories[i]);
    }
    return companyName + " (" + requisites + ") — " + getFullName() +
           ", тел.: " + getPhone() + " [" + catsStr + "]";
}
