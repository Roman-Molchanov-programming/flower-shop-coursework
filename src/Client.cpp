#include "Client.h"
#include <utility>

Client::Client(std::string lastName,
               std::string firstName,
               std::string middleName,
               std::string phone,
               std::string deliveryAddress)
    : Person(std::move(lastName), std::move(firstName), std::move(middleName), std::move(phone)),
      deliveryAddress(std::move(deliveryAddress)) {}

const std::string& Client::getDeliveryAddress() const {
    return deliveryAddress;
}

void Client::setDeliveryAddress(const std::string& address) {
    deliveryAddress = address;
}
