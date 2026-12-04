#pragma once

#include "sales.h"

#include <map>

namespace pharma {

class SalesCompany {
public:
    explicit SalesCompany(std::string name);

    Catalog& catalog() noexcept;
    PriceList& prices() noexcept;
    Inventory& inventory() noexcept;
    const std::string& name() const noexcept;

    void receive(PurchaseOrder& order, const GoodsReceipt& receipt);
    void reserve(SalesOrder& order, const CustomerAgreement& agreement, Day until);
    void cancel(SalesOrder& order);
    std::string dispatch(SalesOrder& order, const CustomerAgreement& agreement,
                         const DispatchPlan& plan, std::vector<Prescription>& prescriptions);
    void recordTemperature(std::string_view shipmentId, const TemperatureSample& sample);
    void deliver(std::string_view shipmentId, const DeliveryProof& proof);
    void postPayment(std::string_view pharmacyId, const Payment& payment);
    CreditNote acceptReturn(const ReturnRequest& request, int returnDays);
    SalesReport salesReport(Day from, Day until) const;
    DeliveryPerformance deliveryReport(Day from, Day until) const;

    const Shipment& shipment(std::string_view id) const;
    const ReceivableAccount& account(std::string_view pharmacyId) const;

private:
    Shipment& editableShipment(std::string_view id);
    ReceivableAccount& editableAccount(std::string_view pharmacyId);
    bool dispatched(std::string_view orderId) const;

    std::string name_;
    Catalog catalog_;
    PriceList prices_;
    Inventory inventory_;
    std::map<std::string, Shipment, std::less<>> shipments_;
    std::map<std::string, ReceivableAccount, std::less<>> accounts_;
    std::map<std::string, ReturnRequest, std::less<>> returns_;
};

} // namespace pharma
