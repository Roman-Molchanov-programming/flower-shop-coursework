#include "Person.h"
#include <utility>

Person::Person(std::string lastName,
               std::string firstName,
               std::string middleName,
               std::string phone)
    : lastName(std::move(lastName)),
      firstName(std::move(firstName)),
      middleName(std::move(middleName)),
      phone(std::move(phone)) {}

const std::string& Person::getLastName() const {
    return lastName;
}

const std::string& Person::getFirstName() const {
    return firstName;
}

const std::string& Person::getMiddleName() const {
    return middleName;
}

const std::string& Person::getPhone() const {
    return phone;
}

std::string Person::getFullName() const {
    std::string full = lastName;
    if (!firstName.empty()) {
        if (!full.empty()) {
            full += " ";
        }
        full += firstName;
    }
    if (!middleName.empty()) {
        if (!full.empty()) {
            full += " ";
        }
        full += middleName;
    }
    return full;
}

void Person::setLastName(std::string newLastName) {
    lastName = std::move(newLastName);
}

void Person::setFirstName(std::string newFirstName) {
    firstName = std::move(newFirstName);
}

void Person::setMiddleName(std::string newMiddleName) {
    middleName = std::move(newMiddleName);
}

void Person::setPhone(std::string newPhone) {
    phone = std::move(newPhone);
}
