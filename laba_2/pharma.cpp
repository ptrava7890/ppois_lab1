#include "pharma.h"

#include <algorithm>
#include <utility>

namespace pharma {
namespace {

template <typename Records>
auto& requireRecord(Records& records, std::string_view key, std::string_view description) {
    const auto found = records.find(key);
    if (found == records.end()) {
        throw NotFoundError(std::string(description) + " not found: " + std::string(key));
    }
    return found->second;
}

std::string invoiceIdFor(std::string_view orderId) { return "INV-" + std::string(orderId); }

} // namespace

SalesCompany::SalesCompany(std::string name) : name_(std::move(name)) {
    if (name_.empty()) {
        throw ValidationError("Company needs a name");
    }
}

Catalog& SalesCompany::catalog() noexcept { return catalog_; }
PriceList& SalesCompany::prices() noexcept { return prices_; }
Inventory& SalesCompany::inventory() noexcept { return inventory_; }
const std::string& SalesCompany::name() const noexcept { return name_; }

void SalesCompany::receive(PurchaseOrder& order, const GoodsReceipt& receipt) {
    auto completed = order;
    completed.complete(receipt);
    inventory_.receive(receipt, order, catalog_);
    order = std::move(completed);
}

void SalesCompany::reserve(SalesOrder& order, const CustomerAgreement& agreement, Day until) {
    if (dispatched(order.id())) {
        throw DuplicateError("Order was already dispatched");
    }
    auto next = order;
    next.markReserved();
    const auto found = accounts_.find(order.pharmacy().id);
    const Money outstanding = found == accounts_.end() ? 0 : found->second.outstanding();
    order.checkCredit(agreement, outstanding, order.placed());
    inventory_.reserve(order.id(), order.stockDemands(), catalog_, order.placed(), until);
    order = std::move(next);
}

void SalesCompany::cancel(SalesOrder& order) {
    auto next = order;
    next.cancel();
    if (order.status() == SalesStatus::reserved) {
        inventory_.release(order.id());
    }
    order = std::move(next);
}

std::string SalesCompany::dispatch(SalesOrder& order, const CustomerAgreement& agreement,
                                   const DispatchPlan& plan, std::vector<Prescription>& prescriptions) {
    if (shipments_.contains(plan.shipmentId) || dispatched(order.id())) {
        throw DuplicateError("Shipment or order already dispatched");
    }
    auto nextOrder = order;
    nextOrder.markDispatched(plan.departed);
    const auto& held = inventory_.reservation(order.id());
    if (!held.canShipOn(plan.departed)) {
        throw StockError("Reservation expired before dispatch");
    }

    auto nextPrescriptions = prescriptions;
    for (const SalesLine& line : order.lines()) {
        line.consumePrescription(order.pharmacy(), catalog_.saleable(line.sku, plan.departed),
                                 nextPrescriptions, plan.departed);
    }

    Parcel parcel("PARCEL-" + plan.shipmentId, "SEAL-" + plan.shipmentId, held, catalog_);
    Shipment shipping(order.id(), order.pharmacy(), std::move(parcel), plan);
    std::string invoiceId = invoiceIdFor(order.id());
    Invoice bill(invoiceId, nextOrder, agreement, catalog_, plan.departed);

    auto nextAccounts = accounts_;
    auto account = nextAccounts.try_emplace(order.pharmacy().id, order.pharmacy().id).first;
    order.checkCredit(agreement, account->second.outstanding(), plan.departed);
    account->second.open(bill);
    auto nextShipments = shipments_;
    nextShipments.emplace(plan.shipmentId, std::move(shipping));

    inventory_.dispatch(order.id(), catalog_, plan.departed);
    accounts_.swap(nextAccounts);
    shipments_.swap(nextShipments);
    prescriptions.swap(nextPrescriptions);
    order = std::move(nextOrder);
    return invoiceId;
}

void SalesCompany::recordTemperature(std::string_view shipmentId, const TemperatureSample& sample) {
    editableShipment(shipmentId).record(sample);
}

void SalesCompany::deliver(std::string_view shipmentId, const DeliveryProof& proof) {
    editableShipment(shipmentId).deliver(proof);
}

void SalesCompany::postPayment(std::string_view pharmacyId, const Payment& payment) {
    editableAccount(pharmacyId).pay(payment);
}

CreditNote SalesCompany::acceptReturn(const ReturnRequest& request, int returnDays) {
    if (returns_.contains(request.id())) {
        throw DuplicateError("Return request was already accepted");
    }
    const Shipment& shipped = shipment(request.shipmentId());
    request.verify(shipped, returnDays);
    for (const ReturnLine& line : request.lines()) {
        int previouslyReturned = 0;
        for (const auto& [id, recorded] : returns_) {
            if (recorded.shipmentId() == request.shipmentId()) {
                previouslyReturned = addPacks(previouslyReturned, recorded.packsFrom(line.batchCode));
            }
        }
        if (!line.fits(shipped, previouslyReturned)) {
            throw ReturnError("Cumulative returns exceed the shipped quantity");
        }
    }

    ReceivableAccount& client = editableAccount(shipped.pharmacy().id);
    const Invoice& invoice = client.invoice(invoiceIdFor(shipped.orderId()));
    CreditNote note{"CN-" + request.id(), invoice.id(), request.id(), request.creditFor(invoice), request.filed()};
    auto next = returns_;
    next.emplace(request.id(), request);
    client.credit(note);
    returns_.swap(next);
    return note;
}

SalesReport SalesCompany::salesReport(Day from, Day until) const {
    SalesReport report(from, until);
    for (const auto& [id, account] : accounts_) {
        account.reportTo(report);
    }
    return report;
}

DeliveryPerformance SalesCompany::deliveryReport(Day from, Day until) const {
    DeliveryPerformance report(from, until);
    for (const auto& [id, shipped] : shipments_) {
        report.include(shipped);
    }
    return report;
}

const Shipment& SalesCompany::shipment(std::string_view id) const {
    return requireRecord(shipments_, id, "Shipment");
}

const ReceivableAccount& SalesCompany::account(std::string_view pharmacyId) const {
    return requireRecord(accounts_, pharmacyId, "Pharmacy account");
}

Shipment& SalesCompany::editableShipment(std::string_view id) { return requireRecord(shipments_, id, "Shipment"); }
ReceivableAccount& SalesCompany::editableAccount(std::string_view pharmacyId) {
    return requireRecord(accounts_, pharmacyId, "Pharmacy account");
}

bool SalesCompany::dispatched(std::string_view orderId) const {
    return std::any_of(shipments_.begin(), shipments_.end(), [&](const auto& item) {
        return item.second.orderId() == orderId;
    });
}

} // namespace pharma
