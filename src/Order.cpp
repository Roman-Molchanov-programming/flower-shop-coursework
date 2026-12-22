#include "Order.h"
#include <numeric>
#include <ostream>
#include <utility>

Order::Order(int orderId,
             Employee employee,
             Client client,
             std::string executionDate,
             std::string deliveryTime,
             DeliveryMethod deliveryMethod,
             OrderStatus status)
    : orderId(orderId),
      employee(std::move(employee)),
      client(std::move(client)),
      executionDate(std::move(executionDate)),
      deliveryTime(std::move(deliveryTime)),
      deliveryMethod(deliveryMethod),
      status(status) {}

int Order::getOrderId() const {
    return orderId;
}

const Employee& Order::getEmployee() const {
    return employee;
}

const Client& Order::getClient() const {
    return client;
}

const std::string& Order::getExecutionDate() const {
    return executionDate;
}

const std::string& Order::getDeliveryTime() const {
    return deliveryTime;
}

DeliveryMethod Order::getDeliveryMethod() const {
    return deliveryMethod;
}

const std::vector<OrderLine>& Order::getLines() const {
    return lines;
}

OrderStatus Order::getStatus() const {
    return status;
}

void Order::addItem(const ProductItem& item, int quantity) {
    if (quantity <= 0) {
        return;
    }
    lines.push_back(OrderLine{item.getSku(), item.getTitle(), item.getPrice(), quantity});
}

void Order::addOrderLine(const OrderLine& line) {
    if (line.quantity > 0) {
        lines.push_back(line);
    }
}

double Order::calculateTotal() const {
    return std::accumulate(
        lines.begin(),
        lines.end(),
        0.0,
        [](double sum, const OrderLine& line) {
            return sum + (line.unitPrice * static_cast<double>(line.quantity));
        });
}

void Order::setStatus(OrderStatus newStatus) {
    status = newStatus;
}

bool Order::operator==(const Order& other) const noexcept {
    return orderId == other.orderId;
}

std::ostream& operator<<(std::ostream& os, const Order& order) {
    const char* statusTag = "[АКТИВЕН]";
    if (order.status == OrderStatus::COMPLETED) {
        statusTag = "[ВЫПОЛНЕН]";
    } else if (order.status == OrderStatus::CANCELLED) {
        statusTag = "[ОТМЕНЁН]";
    }
    os << "Заказ №" << order.orderId
       << " | Дата: " << order.executionDate << " " << order.deliveryTime
       << " | Клиент: " << order.client.getFullName()
       << " | Сумма: " << order.calculateTotal() << " BYN "
       << statusTag;
    return os;
}
