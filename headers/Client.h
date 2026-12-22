#ifndef CLIENT_H
#define CLIENT_H

#include "Person.h"
#include <string>

class Client : public Person {
private:
    std::string deliveryAddress;

public:
    Client(std::string lastName,
           std::string firstName,
           std::string middleName,
           std::string phone,
           std::string deliveryAddress = "");

    [[nodiscard]] const std::string& getDeliveryAddress() const;
    void setDeliveryAddress(const std::string& address);
};

#endif
