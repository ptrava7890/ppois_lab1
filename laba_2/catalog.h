#pragma once

#include "errors.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pharma {

using Day = std::chrono::sys_days;
using Money = std::int64_t;

Day day(int year, unsigned month, unsigned date);
Money addMoney(Money left, Money right);
Money packCost(Money unitPrice, int packs);
int addPacks(int left, int right);

class Address {
public:
    std::string city;
    std::string street;
    std::string building;
    std::string postalCode;

    bool deliverable() const;
    bool sameLocation(const Address& other) const;
};

class Contact {
public:
    std::string name;
    std::string email;
    std::string phone;

    bool canEmail() const;
    bool canCall() const;
    bool reachable() const;
};

class TemperatureRange {
public:
    TemperatureRange(int minimum, int maximum);
    bool contains(int temperature) const noexcept;
    bool covers(const TemperatureRange& range) const noexcept;
    std::optional<TemperatureRange> intersection(const TemperatureRange& range) const;

private:
    int minimum_;
    int maximum_;
};

class Manufacturer {
public:
    std::string id;
    std::string name;
    std::string country;
    Day approvedFrom;
    Day approvedUntil;

    bool approvedOn(Day on) const;
};

class Medicine {
public:
    std::string sku;
    std::string name;
    Manufacturer manufacturer;
    int unitsPerPack;
    TemperatureRange storage;
    int minimumShelfDays;
    bool prescriptionOnly;

    void validate() const;
    bool sellableOn(Day expires, Day on) const;
    bool acceptsStorage(const TemperatureRange& range) const;
    int unitsIn(int packs) const;
};

class Authorization {
public:
    std::string number;
    std::string sku;
    Day validFrom;
    Day validUntil;

    bool permits(const Medicine& medicine, Day on) const;
    bool expiresWithin(Day on, int days) const;
};

class Catalog {
public:
    void add(const Medicine& medicine);
    void authorize(const Authorization& authorization);
    const Medicine& find(std::string_view sku) const;
    const Medicine& saleable(std::string_view sku, Day on) const;
    std::vector<std::string> expiringAuthorizations(Day on, int days) const;

private:
    std::vector<Medicine> medicines_;
    std::vector<Authorization> authorizations_;
};

class Supplier {
public:
    std::string id;
    std::string name;
    Address address;
    Contact contact;
    Day licenseUntil;
    TemperatureRange transport;

    bool eligibleOn(Day on) const;
    bool canSupply(const Medicine& medicine, Day on) const;
};

class Pharmacy {
public:
    std::string id;
    std::string name;
    Address address;
    Contact contact;
    Day licenseUntil;
    bool handlesPrescriptions;

    bool eligibleOn(Day on) const;
    bool canBuy(const Medicine& medicine, Day on) const;
};

class SupplyAgreement {
public:
    std::string supplierId;
    Day starts;
    Day ends;
    int minimumPacks;
    int leadDays;

    bool permits(const Supplier& supplier, const Medicine& medicine, int packs, Day on) const;
    Day deliveryDeadline(Day ordered) const;
    bool onTime(Day ordered, Day received) const;
};

class CustomerAgreement {
public:
    std::string pharmacyId;
    Day starts;
    Day ends;
    int termDays;
    Money creditLimit;
    int discountBasisPoints;

    bool activeFor(const Pharmacy& pharmacy, Day on) const;
    Day dueOn(Day invoiceDay) const;
    Money discounted(Money price) const;
    bool permitsCredit(Money outstanding, Money orderTotal) const;
};

class Prescription {
public:
    Prescription(std::string number, std::string pharmacyId, std::string sku,
                 Day starts, Day ends, int packs);
    const std::string& number() const noexcept;
    int remainingPacks() const noexcept;
    bool permits(const Pharmacy& pharmacy, const Medicine& medicine, int packs, Day on) const;
    void consume(const Pharmacy& pharmacy, const Medicine& medicine, int packs, Day on);

private:
    std::string number_;
    std::string pharmacyId_;
    std::string sku_;
    Day starts_;
    Day ends_;
    int remainingPacks_;
};

class PriceTier {
public:
    std::string sku;
    Day starts;
    Day ends;
    int minimumPacks;
    Money unitPrice;

    void validate() const;
    bool applies(const Medicine& medicine, int packs, Day on) const;
    bool conflicts(const PriceTier& other) const;
};

class PriceList {
public:
    void add(const PriceTier& tier);
    Money quote(const Medicine& medicine, int packs, Day on, const CustomerAgreement& agreement) const;
    std::vector<PriceTier> activeFor(const Medicine& medicine, Day on) const;

private:
    std::vector<PriceTier> tiers_;
};

} // namespace pharma
