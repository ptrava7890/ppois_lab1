#pragma once

#include "stock.h"

namespace pharma {

class Carrier {
public:
    std::string id;
    std::string name;
    Contact dispatcher;
    Day approvedUntil;

    bool approvedOn(Day on) const;
};

class Courier {
public:
    std::string id;
    std::string name;
    std::string carrierId;
    Contact contact;
    Day trainingUntil;

    bool qualifiesFor(const Carrier& carrier, Day on) const;
};

class Parcel;

class Vehicle {
public:
    std::string plate;
    std::string carrierId;
    int capacity;
    TemperatureRange compartment;
    Day inspectionUntil;

    bool canCarry(const Carrier& carrier, const Parcel& parcel, Day on) const;
};

class RouteStop {
public:
    std::string pharmacyId;
    Address destination;
    Day earliest;
    Day latest;

    void validate() const;
    bool matches(const Pharmacy& pharmacy) const;
    bool inWindow(Day on) const;
};

class DeliveryRoute {
public:
    DeliveryRoute(std::string id, Address origin);
    void add(const RouteStop& stop);
    const RouteStop& stopFor(const Pharmacy& pharmacy) const;
    bool canDepartFor(const Pharmacy& pharmacy, Day departure) const;
    int stopsIn(std::string_view city) const;

    const std::string& id() const noexcept;

private:
    std::string id_;
    Address origin_;
    std::vector<RouteStop> stops_;
};

class TemperatureSample {
public:
    Day measured;
    int minuteOfDay;
    int celsius;
    std::string probeId;

    void validate() const;
    bool earlierThan(const TemperatureSample& other) const;
};

class TemperatureLog {
public:
    explicit TemperatureLog(std::string plate);
    void append(const TemperatureSample& sample);
    bool passed(const TemperatureRange& range, Day departed, Day delivered) const;
    int excursions(const TemperatureRange& range) const;

private:
    std::string plate_;
    std::vector<TemperatureSample> samples_;
};

class Parcel {
public:
    Parcel(std::string label, std::string seal, const Reservation& reservation, const Catalog& catalog);
    int totalPacks() const;
    int packsFrom(std::string_view batchCode, std::string_view sku) const;
    bool acceptsSeal(std::string_view seal, bool intact) const;

    const std::string& label() const noexcept;
    const TemperatureRange& acceptedRange() const noexcept;

private:
    std::string label_;
    std::string seal_;
    std::vector<Allocation> contents_;
    TemperatureRange acceptedRange_;
};

class DispatchPlan {
public:
    std::string shipmentId;
    Carrier carrier;
    Courier courier;
    Vehicle vehicle;
    DeliveryRoute route;
    Day departed;

    void verify(const Pharmacy& pharmacy, const Parcel& parcel) const;
};

class DeliveryProof {
public:
    std::string shipmentId;
    std::string pharmacyId;
    Day received;
    std::string signedBy;
    std::string seal;
    bool intact;

    bool acknowledges(const DispatchPlan& plan, const Pharmacy& pharmacy, const Parcel& parcel) const;
};

class Shipment {
public:
    Shipment(std::string orderId, Pharmacy pharmacy, Parcel parcel, DispatchPlan plan);
    void record(const TemperatureSample& sample);
    void deliver(const DeliveryProof& proof);
    bool canReturnOn(Day on, int days) const;
    bool late() const;
    int temperatureExcursions() const;

    const std::string& id() const noexcept;
    const std::string& orderId() const noexcept;
    const Pharmacy& pharmacy() const noexcept;
    const Parcel& parcel() const noexcept;
    Day departed() const noexcept;
    bool delivered() const noexcept;

private:
    std::string orderId_;
    Pharmacy pharmacy_;
    Parcel parcel_;
    DispatchPlan plan_;
    TemperatureLog log_;
    std::optional<DeliveryProof> proof_;
};

class DeliveryQuote {
public:
    std::string carrierId;
    std::string routeId;
    Day validUntil;
    Money flatCharge;
    Money chargePerPack;

    Money amountFor(const DispatchPlan& plan, const Parcel& parcel) const;
};

class DeliveryPerformance {
public:
    DeliveryPerformance(Day from, Day until);
    void include(const Shipment& shipment);
    double onTimePercent() const noexcept;
    int excursions() const noexcept;

private:
    Day from_;
    Day until_;
    int delivered_ = 0;
    int late_ = 0;
    int excursions_ = 0;
};

} // namespace pharma
