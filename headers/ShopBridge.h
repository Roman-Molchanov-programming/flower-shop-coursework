#ifndef SHOPBRIDGE_H
#define SHOPBRIDGE_H

#include "FlowerShopManager.h"
#include <QDate>
#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <map>
#include <string>
#include <vector>

class ShopBridge : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList catalogItems READ getCatalogItems NOTIFY dataChanged)
    Q_PROPERTY(QVariantList availableFlowers READ getAvailableFlowers NOTIFY dataChanged)
    Q_PROPERTY(QVariantList availableAccessories READ getAvailableAccessories NOTIFY dataChanged)
    Q_PROPERTY(QVariantList suppliersList READ getSuppliersList NOTIFY dataChanged)
    Q_PROPERTY(QVariantList presetSuppliersList READ getPresetSuppliersList NOTIFY dataChanged)
    Q_PROPERTY(QVariantList selectedSupplierItems READ getSelectedSupplierItems NOTIFY supplierSelectionChanged)
    Q_PROPERTY(QVariantList purchaseDraft READ getPurchaseDraft NOTIFY draftChanged)
    Q_PROPERTY(QVariantList allPurchaseDrafts READ getAllPurchaseDrafts NOTIFY draftChanged)
    Q_PROPERTY(QVariantList bouquetDraft READ getBouquetDraft NOTIFY draftChanged)
    Q_PROPERTY(QVariantList cartItems READ getCartItems NOTIFY cartChanged)
    Q_PROPERTY(double cartTotal READ getCartTotal NOTIFY cartChanged)
    Q_PROPERTY(QVariantList ordersList READ getOrdersList NOTIFY dataChanged)
    Q_PROPERTY(bool isAuthenticated READ isAuthenticated NOTIFY authChanged)
    Q_PROPERTY(bool isAdmin READ isAdmin NOTIFY authChanged)
    Q_PROPERTY(QString currentEmployeeName READ currentEmployeeName NOTIFY authChanged)

private:
    struct CartEntry {
        QString sku;
        QString title;
        double unitPrice = 0.0;
        int quantity = 0;
        QString imagePath;
    };

    FlowerShopManager manager;
    std::vector<Supplier> presetSuppliers;
    std::string currentEmployeeLogin;
    QString activeSupplierCompany;
    std::map<std::string, std::vector<PurchaseOrderLine>> purchaseDraftsBySupplier;
    std::vector<std::pair<QString, int>> bouquetDraftEntries;
    std::vector<CartEntry> cart;
    int nextOrderId = 1;

    void seedInitialData();
    void initPresetSuppliers();
    void validateExecutionDate(const QString& dateStr) const;
    void validateFullName(const QString& fullName) const;
    void validatePhone(const QString& phone) const;
    void validateDeliveryTime(const QString& timeStr, const QString& dateStr) const;
    [[nodiscard]] QString findImagePathForSku(const std::string& sku) const;
    [[nodiscard]] QString saveQrImageToFile(const std::string& payload, const std::string& fileStem) const;
    [[nodiscard]] bool printQrCard(const QString& dialogTitle,
                                   const QString& heading,
                                   const QString& subtitle,
                                   const QString& footerText,
                                   const std::string& qrPayload);

public:
    explicit ShopBridge(QObject* parent = nullptr);

    [[nodiscard]] QVariantList getCatalogItems() const;
    [[nodiscard]] QVariantList getAvailableFlowers() const;
    [[nodiscard]] QVariantList getAvailableAccessories() const;
    [[nodiscard]] QVariantList getSuppliersList() const;
    [[nodiscard]] QVariantList getPresetSuppliersList() const;
    [[nodiscard]] QVariantList getSelectedSupplierItems() const;
    [[nodiscard]] QVariantList getPurchaseDraft() const;
    [[nodiscard]] QVariantList getAllPurchaseDrafts() const;
    [[nodiscard]] QVariantList getBouquetDraft() const;
    [[nodiscard]] QVariantList getCartItems() const;
    [[nodiscard]] double getCartTotal() const;
    [[nodiscard]] QVariantList getOrdersList() const;

    Q_INVOKABLE [[nodiscard]] QString getActiveSupplierCompany() const;
    Q_INVOKABLE [[nodiscard]] QString getNextBouquetSku() const;
    Q_INVOKABLE QString resolveImageUrl(const QString& relativeImagePath) const;
    Q_INVOKABLE QString pickAndAttachImage(const QString& entityKind, const QString& entityKey);
    Q_INVOKABLE bool removeImage(const QString& entityKind, const QString& entityKey);
    Q_INVOKABLE QVariantMap evaluateBouquetQuality(int bouquetQuantity = 1) const;
    Q_INVOKABLE QVariantMap recommendBouquets(const QString& favoriteSku, double maxBudget, int bouquetQuantity = 1) const;
    Q_INVOKABLE bool applyRecommendationToDraft(const QVariantList& components, const QString& suggestedTitle, const QString& suggestedStyle);
    Q_INVOKABLE void selectSupplier(const QString& company);
    Q_INVOKABLE void removeBouquetComponent(const QString& sku);
    Q_INVOKABLE bool setBouquetComponentQuantity(const QString& sku, int newQuantity);
    Q_INVOKABLE QString readRootReport();
    Q_INVOKABLE QString readRootLog();
    Q_INVOKABLE bool setItemStock(const QString& sku, int newStock);
    Q_INVOKABLE bool removeCatalogItem(const QString& sku);

    Q_INVOKABLE QVariantMap generateProductQrLabel(const QString& sku);
    Q_INVOKABLE bool printProductQrLabel(const QString& sku);
    Q_INVOKABLE QVariantMap generateOrderQrReceipt(int orderId);
    Q_INVOKABLE bool printOrderQrReceipt(int orderId);

    Q_INVOKABLE bool addPresetSupplier(const QString& presetCompany);
    Q_INVOKABLE bool createCustomSupplier(const QString& lastName,
                                          const QString& firstName,
                                          const QString& middleName,
                                          const QString& phone,
                                          const QString& company,
                                          const QString& requisites,
                                          int categoryIndex,
                                          const QVariantList& chosenPresetItems,
                                          const QVariantMap& customItem);
    Q_INVOKABLE bool updateSupplier(const QString& originalCompany,
                                    const QString& lastName,
                                    const QString& firstName,
                                    const QString& middleName,
                                    const QString& phone,
                                    const QString& company,
                                    const QString& requisites);
    Q_INVOKABLE bool removeSupplier(const QString& company);
    Q_INVOKABLE QString getLogs(int maxLines = 100) const;

    Q_INVOKABLE bool addSupplierItemToPurchase(const QString& sku, int quantity);
    Q_INVOKABLE void clearPurchaseDraft();
    Q_INVOKABLE void clearAllPurchaseDrafts();
    Q_INVOKABLE bool confirmPurchase(const QString& supplierCompany);
    Q_INVOKABLE bool confirmAllPurchases();

    Q_INVOKABLE bool addBouquetComponent(const QString& sku, int quantity);
    Q_INVOKABLE void clearBouquetDraft();
    Q_INVOKABLE bool createBouquet(const QString& title,
                                   const QString& sku,
                                   int bouquetQuantity,
                                   double laborCost,
                                   const QString& style);

    Q_INVOKABLE bool addToCart(const QString& sku, int quantity);
    Q_INVOKABLE bool updateCartQuantity(const QString& sku, int newQuantity);
    Q_INVOKABLE void removeFromCart(const QString& sku);
    Q_INVOKABLE void clearCart();

    [[nodiscard]] bool isAuthenticated() const;
    [[nodiscard]] bool isAdmin() const;
    [[nodiscard]] QString currentEmployeeName() const;

    Q_INVOKABLE bool loginWithPassword(const QString& login, const QString& password);
    Q_INVOKABLE void logout();

    Q_INVOKABLE QVariantList getEmployeesList() const;
    Q_INVOKABLE QVariantMap addEmployeeWithAuth(const QString& lastName,
                                                const QString& firstName,
                                                const QString& middleName,
                                                const QString& phone,
                                                const QString& position,
                                                const QString& shift,
                                                int roleIndex,
                                                const QString& login,
                                                const QString& password);
    Q_INVOKABLE bool updateEmployee(const QString& originalLogin,
                                    const QString& lastName,
                                    const QString& firstName,
                                    const QString& middleName,
                                    const QString& phone,
                                    const QString& position,
                                    const QString& shift,
                                    int roleIndex,
                                    const QString& login,
                                    bool changePassword,
                                    const QString& newPassword);
    Q_INVOKABLE bool removeEmployee(const QString& login);

    Q_INVOKABLE bool checkoutCart(const QString& clientName,
                                  const QString& clientPhone,
                                  const QString& executionDate,
                                  const QString& deliveryTime,
                                  bool isDelivery,
                                  const QString& deliveryAddress);

    Q_INVOKABLE bool completeOrder(int orderId);
    Q_INVOKABLE bool cancelOrder(int orderId);
    Q_INVOKABLE bool deleteOrder(int orderId);

    Q_INVOKABLE bool saveData(const QString& dirPath);
    Q_INVOKABLE bool loadData(const QString& dirPath);
    Q_INVOKABLE QString getReportPreview() const;
    Q_INVOKABLE bool exportReport(const QString& filePath);

signals:
    void dataChanged();
    void supplierSelectionChanged();
    void draftChanged();
    void cartChanged();
    void authChanged();
    void notification(const QString& message, bool isError);
};

#endif
