#pragma once

#include "delivery.h"

namespace pharma {

class SalesLine {
public:
    std::string sku;
    int packs;
    Money unitPrice;
    std::optional<std::string> prescriptionNumber;

    Money amount() const;
    void consumePrescription(const Pharmacy& pharmacy, const Medicine& medicine,
                             std::vector<Prescription>& prescriptions, Day on) const;
};

enum class SalesStatus { draft, reserved, dispatched, cancelled };

class SalesOrder {
public:
    SalesOrder(std::string id, Pharmacy pharmacy, Day placed);
    void add(std::string_view sku, int packs, std::optional<std::string> prescription,
             const Catalog& catalog, const PriceList& prices, const CustomerAgreement& agreement);
    Money total() const;
    std::vector<StockDemand> stockDemands() const;
    void checkCredit(const CustomerAgreement& agreement, Money outstanding, Day on) const;
    void markReserved();
    void markDispatched(Day on);
    void cancel();

    const std::string& id() const noexcept;
    const Pharmacy& pharmacy() const noexcept;
    Day placed() const noexcept;
    SalesStatus status() const noexcept;
    const std::vector<SalesLine>& lines() const noexcept;

private:
    std::string id_;
    Pharmacy pharmacy_;
    Day placed_;
    SalesStatus status_ = SalesStatus::draft;
    std::vector<SalesLine> lines_;
};

class InvoiceLine {
public:
    std::string sku;
    std::string description;
    int packs;
    Money unitPrice;

    Money amount() const;
    Money refundable(int quantity) const;
};

class Invoice;

class Payment {
public:
    std::string id;
    std::string invoiceId;
    Money amount;
    Day posted;
    std::string bankReference;

    void verify(const Invoice& invoice) const;
};

class CreditNote {
public:
    std::string id;
    std::string invoiceId;
    std::string returnId;
    Money amount;
    Day issued;

    void verify(const Invoice& invoice) const;
};

class Invoice {
public:
    Invoice(std::string id, const SalesOrder& order, const CustomerAgreement& agreement,
            const Catalog& catalog, Day issued);
    Money total() const;
    Money balance() const;
    Money refundDue() const;
    Money refundable(std::string_view sku, int quantity) const;
    bool overdue(Day on) const;
    void applyPayment(const Payment& payment);
    void applyCredit(const CreditNote& credit);

    const std::string& id() const noexcept;
    const std::string& pharmacyId() const noexcept;
    Day issued() const noexcept;
    Day due() const noexcept;
    Money credited() const noexcept;

private:
    std::string id_;
    std::string pharmacyId_;
    Day issued_;
    Day due_;
    std::vector<InvoiceLine> lines_;
    Money paid_ = 0;
    Money credited_ = 0;
};

class SalesReport;

class ReceivableAccount {
public:
    explicit ReceivableAccount(std::string pharmacyId);
    void open(const Invoice& invoice);
    void pay(const Payment& payment);
    void credit(const CreditNote& credit);
    Money outstanding() const;
    Money overdueTotal(Day on) const;
    void reportTo(SalesReport& report) const;

    const Invoice& invoice(std::string_view id) const;

private:
    Invoice& editableInvoice(std::string_view id);

    std::string pharmacyId_;
    std::vector<Invoice> invoices_;
    std::vector<Payment> payments_;
    std::vector<CreditNote> credits_;
};

class ReturnLine {
public:
    std::string sku;
    std::string batchCode;
    int packs;
    std::string reason;

    bool fits(const Shipment& shipment, int previouslyReturned) const;
    Money creditFor(const Invoice& invoice) const;
};

class ReturnRequest {
public:
    ReturnRequest(std::string id, std::string shipmentId, std::string pharmacyId, Day filed);
    void add(const ReturnLine& line);
    void verify(const Shipment& shipment, int returnDays) const;
    Money creditFor(const Invoice& invoice) const;
    int packsFrom(std::string_view batchCode) const;

    const std::string& id() const noexcept;
    const std::string& shipmentId() const noexcept;
    Day filed() const noexcept;
    const std::vector<ReturnLine>& lines() const noexcept;

private:
    std::string id_;
    std::string shipmentId_;
    std::string pharmacyId_;
    Day filed_;
    std::vector<ReturnLine> lines_;
};

class SalesReport {
public:
    SalesReport(Day from, Day until);
    void include(const Invoice& invoice);
    void include(const CreditNote& credit);
    Money net() const noexcept;

    int invoiceCount() const noexcept;
    Money gross() const noexcept;
    Money credits() const noexcept;

private:
    Day from_;
    Day until_;
    int invoiceCount_ = 0;
    Money gross_ = 0;
    Money credits_ = 0;
};

} // namespace pharma
