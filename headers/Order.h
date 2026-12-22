#ifndef ORDER_H
#define ORDER_H

#include "Client.h"
#include "Employee.h"
#include "Enums.h"
#include "ProductItem.h"
#include <iosfwd>
#include <string>
#include <vector>

struct OrderLine {
    std::string sku;
    std::string title;
    double unitPrice = 0.0;
    int quantity = 0;
};

class Order {
private:
    int orderId;
    Employee employee;
    Client client;
    std::string executionDate;
    std::string deliveryTime;
    DeliveryMethod deliveryMethod;
    std::vector<OrderLine> lines;
    OrderStatus status;

public:
    Order(int orderId,
          Employee employee,
          Client client,
          std::string executionDate,
          std::string deliveryTime = "",
          DeliveryMethod deliveryMethod = DeliveryMethod::PICKUP,
          OrderStatus status = OrderStatus::NEW);

    [[nodiscard]] int getOrderId() const;
    [[nodiscard]] const Employee& getEmployee() const;
    [[nodiscard]] const Client& getClient() const;
    [[nodiscard]] const std::string& getExecutionDate() const;
    [[nodiscard]] const std::string& getDeliveryTime() const;
    [[nodiscard]] DeliveryMethod getDeliveryMethod() const;
    [[nodiscard]] const std::vector<OrderLine>& getLines() const;
    [[nodiscard]] OrderStatus getStatus() const;

    void addItem(const ProductItem& item, int quantity);
    void addOrderLine(const OrderLine& line);
    [[nodiscard]] double calculateTotal() const;
    void setStatus(OrderStatus newStatus);

    [[nodiscard]] bool operator==(const Order& other) const noexcept;
    friend std::ostream& operator<<(std::ostream& os, const Order& order);
};

#endif
