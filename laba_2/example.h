#pragma once

#include "pharma.h"

#include <utility>

namespace pharma::example {

inline Day january(unsigned date) { return day(2026, 1, date); }
inline Day yearEnd() { return day(2026, 12, 31); }
inline Address warehouseAddress() { return {"Minsk", "Warehouse Street", "10", "220000"}; }
inline Contact contact() { return {"Duty officer", "office@example.test", "+375 00 000 00 00"}; }

inline Pharmacy pharmacy() {
    return {"PH-1", "City Pharmacy", {"Minsk", "Market Street", "5", "220002"}, contact(), yearEnd(), true};
}

inline CustomerAgreement customerAgreement() { return {"PH-1", january(1), yearEnd(), 10, 50000, 1000}; }

inline Supplier supplier() { return {"SUP-1", "Med Factory", warehouseAddress(), contact(), yearEnd(), {16, 20}}; }
inline SupplyAgreement supplyAgreement() { return {"SUP-1", january(1), yearEnd(), 2, 3}; }

inline void configure(SalesCompany& company) {
    const Manufacturer factory{"MAN-1", "Med Factory", "Belarus", january(1), yearEnd()};
    company.catalog().add({"M-01", "Medicine A", factory, 20, {10, 25}, 3, false});
    company.catalog().add({"M-02", "Medicine B", factory, 10, {15, 25}, 3, true});
    company.catalog().authorize({"AUTH-A", "M-01", january(1), yearEnd()});
    company.catalog().authorize({"AUTH-B", "M-02", january(1), yearEnd()});

    company.prices().add({"M-01", january(1), yearEnd(), 1, 1000});
    company.prices().add({"M-01", january(1), yearEnd(), 5, 900});
    company.prices().add({"M-02", january(1), yearEnd(), 1, 1500});

    company.inventory().addZone({"A1", {16, 22}, 160, true});
    company.inventory().addZone({"HOLD", {16, 22}, 25, false});
    company.inventory().addZone({"COLD", {2, 8}, 25, true});
}

inline PurchaseOrder purchase(SalesCompany& company) {
    PurchaseOrder purchase("PO-1", supplier(), january(2));
    purchase.add({"M-01", 12, 500});
    purchase.add({"M-02", 5, 800});
    purchase.submit(supplyAgreement(), company.catalog());
    return purchase;
}

inline GoodsReceipt receipt(bool lastSealIntact = true, std::string lastZone = "A1") {
    const Day received = january(3);
    GoodsReceipt receipt("GR-1", "PO-1", received);
    receipt.add({{"A-EARLY", "M-01", "SUP-1", january(1), january(20), 5, 500},
                 {"A-EARLY", received, 19, 5, true, "Quality officer"}, "A1"});
    receipt.add({{"A-LATE", "M-01", "SUP-1", january(1), day(2026, 7, 1), 7, 500},
                 {"A-LATE", received, 19, 7, true, "Quality officer"}, "A1"});
    receipt.add({{"B-01", "M-02", "SUP-1", january(1), day(2026, 6, 1), 5, 800},
                 {"B-01", received, 19, 5, lastSealIntact, "Quality officer"}, lastZone});
    return receipt;
}

inline void receiveStock(SalesCompany& company) {
    auto incoming = purchase(company);
    company.receive(incoming, receipt());
}

inline SalesOrder order(SalesCompany& company, std::string orderId = "SO-1") {
    SalesOrder order(std::move(orderId), pharmacy(), january(4));
    const auto agreement = customerAgreement();
    order.add("M-01", 6, std::nullopt, company.catalog(), company.prices(), agreement);
    order.add("M-02", 2, "RX-1", company.catalog(), company.prices(), agreement);
    return order;
}

inline std::vector<Prescription> prescriptions() {
    return {Prescription("RX-1", "PH-1", "M-02", january(1), january(12), 4)};
}

inline DispatchPlan plan(std::string shipmentId = "SHP-1") {
    const Carrier carrier{"CAR-1", "Med Logistics", contact(), yearEnd()};
    const Courier courier{"COU-1", "Courier", "CAR-1", contact(), yearEnd()};
    const Vehicle vehicle{"VAN-1", "CAR-1", 20, {17, 21}, yearEnd()};
    const Pharmacy destination = pharmacy();
    DeliveryRoute route("ROUTE-1", warehouseAddress());
    route.add({destination.id, destination.address, january(6), january(6)});
    return {std::move(shipmentId), carrier, courier, vehicle, std::move(route), january(5)};
}

inline DeliveryProof proof(std::string shipmentId = "SHP-1", Day received = january(6)) {
    const std::string seal = "SEAL-" + shipmentId;
    return {std::move(shipmentId), "PH-1", received, "Pharmacy clerk", seal, true};
}

inline void deliver(SalesCompany& company, std::string_view shipmentId = "SHP-1") {
    company.recordTemperature(shipmentId, {january(5), 480, 19, "P-1"});
    company.recordTemperature(shipmentId, {january(6), 540, 20, "P-1"});
    company.deliver(shipmentId, proof(std::string(shipmentId)));
}

} // namespace pharma::example
