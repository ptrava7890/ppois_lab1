#include "sales.h"

#include <algorithm>
#include <utility>

namespace pharma {
namespace {

auto& requireInvoice(auto& invoices, std::string_view id) {
    const auto found = std::find_if(invoices.begin(), invoices.end(), [&](const Invoice& invoice) {
        return invoice.id() == id;
    });
    if (found == invoices.end()) {
        throw NotFoundError("Invoice not found: " + std::string(id));
    }
    return *found;
}

} // namespace

Money SalesLine::amount() const {
    if (sku.empty()) {
        throw ValidationError("Sales line needs a medicine SKU");
    }
    return packCost(unitPrice, packs);
}

void SalesLine::consumePrescription(const Pharmacy& pharmacy, const Medicine& medicine,
                                    std::vector<Prescription>& prescriptions, Day on) const {
    if (!pharmacy.canBuy(medicine, on)) {
        throw AuthorizationError("Pharmacy cannot buy " + medicine.sku);
    }
    if (!medicine.prescriptionOnly) {
        return;
    }
    const auto matches = [&](const Prescription& entry) {
        return prescriptionNumber && entry.number() == *prescriptionNumber;
    };
    const auto found = std::find_if(prescriptions.begin(), prescriptions.end(), matches);
    if (found == prescriptions.end()) {
        throw PrescriptionError("A valid prescription is required for " + medicine.sku);
    }
    if (std::count_if(found, prescriptions.end(), matches) != 1) {
        throw DuplicateError("Prescription number is ambiguous");
    }
    found->consume(pharmacy, medicine, packs, on);
}

SalesOrder::SalesOrder(std::string id, Pharmacy pharmacy, Day placed)
    : id_(std::move(id)), pharmacy_(std::move(pharmacy)), placed_(placed) {
    if (id_.empty()) {
        throw ValidationError("Sales order needs an identifier");
    }
}

void SalesOrder::add(std::string_view sku, int packs, std::optional<std::string> prescription,
                     const Catalog& catalog, const PriceList& prices, const CustomerAgreement& agreement) {
    if (status_ != SalesStatus::draft) {
        throw OrderStateError("Only draft sales orders can be changed");
    }
    if (packs <= 0) {
        throw ValidationError("Sales quantity must be positive");
    }
    const Medicine& medicine = catalog.saleable(sku, placed_);
    if (!agreement.activeFor(pharmacy_, placed_) || !pharmacy_.canBuy(medicine, placed_)) {
        throw AuthorizationError("Pharmacy or agreement cannot cover this order");
    }
    if (medicine.prescriptionOnly && (!prescription || prescription->empty())) {
        throw PrescriptionError("Prescription number is required to add " + medicine.sku);
    }
    if (std::any_of(lines_.begin(), lines_.end(), [&](const SalesLine& line) { return line.sku == sku; })) {
        throw DuplicateError("SKU already exists in this sales order");
    }
    SalesLine line{medicine.sku, packs, prices.quote(medicine, packs, placed_, agreement), std::move(prescription)};
    addMoney(total(), line.amount());
    lines_.push_back(std::move(line));
}

Money SalesOrder::total() const {
    Money result = 0;
    for (const SalesLine& line : lines_) {
        result = addMoney(result, line.amount());
    }
    return result;
}

std::vector<StockDemand> SalesOrder::stockDemands() const {
    std::vector<StockDemand> result;
    result.reserve(lines_.size());
    for (const SalesLine& line : lines_) {
        result.push_back({line.sku, line.packs});
    }
    return result;
}

void SalesOrder::checkCredit(const CustomerAgreement& agreement, Money outstanding, Day on) const {
    if (on < placed_ || !agreement.activeFor(pharmacy_, on)) {
        throw AuthorizationError("Customer agreement is inactive on the transaction date");
    }
    if (!agreement.permitsCredit(outstanding, total())) {
        throw PaymentError("Order exceeds the customer's credit limit");
    }
}

void SalesOrder::markReserved() {
    if (status_ != SalesStatus::draft || lines_.empty()) {
        throw OrderStateError("Only a nonempty draft can be reserved");
    }
    status_ = SalesStatus::reserved;
}

void SalesOrder::markDispatched(Day on) {
    if (status_ != SalesStatus::reserved || on < placed_) {
        throw OrderStateError("Order must be reserved before dispatch");
    }
    status_ = SalesStatus::dispatched;
}

void SalesOrder::cancel() {
    if (status_ != SalesStatus::draft && status_ != SalesStatus::reserved) {
        throw OrderStateError("Only draft and reserved orders can be cancelled");
    }
    status_ = SalesStatus::cancelled;
}

const std::string& SalesOrder::id() const noexcept { return id_; }
const Pharmacy& SalesOrder::pharmacy() const noexcept { return pharmacy_; }
Day SalesOrder::placed() const noexcept { return placed_; }
SalesStatus SalesOrder::status() const noexcept { return status_; }
const std::vector<SalesLine>& SalesOrder::lines() const noexcept { return lines_; }

Money InvoiceLine::amount() const { return packCost(unitPrice, packs); }

Money InvoiceLine::refundable(int quantity) const {
    if (quantity <= 0 || quantity > packs) {
        throw ReturnError("Return exceeds invoice line quantity");
    }
    return packCost(unitPrice, quantity);
}

void Payment::verify(const Invoice& invoice) const {
    if (id.empty() || invoiceId != invoice.id() || posted < invoice.issued() || bankReference.empty()
        || amount <= 0 || amount > invoice.balance()) {
        throw PaymentError("Payment does not match the outstanding invoice balance");
    }
}

void CreditNote::verify(const Invoice& invoice) const {
    if (id.empty() || returnId.empty() || invoiceId != invoice.id() || issued < invoice.issued()
        || amount < 0 || amount > invoice.total() - invoice.credited()) {
        throw PaymentError("Credit note does not match the invoice or exceeds its remaining value");
    }
}

Invoice::Invoice(std::string id, const SalesOrder& order, const CustomerAgreement& agreement,
                 const Catalog& catalog, Day issued)
    : id_(std::move(id)), pharmacyId_(order.pharmacy().id), issued_(issued), due_(agreement.dueOn(issued)) {
    if (id_.empty() || order.status() != SalesStatus::dispatched || issued_ < order.placed()
        || !agreement.activeFor(order.pharmacy(), issued_) || order.lines().empty()) {
        throw PaymentError("Invoice requires a dispatched order and a valid client agreement");
    }
    for (const SalesLine& line : order.lines()) {
        lines_.push_back({line.sku, catalog.find(line.sku).name, line.packs, line.unitPrice});
    }
    total();
}

Money Invoice::total() const {
    Money result = 0;
    for (const InvoiceLine& line : lines_) {
        result = addMoney(result, line.amount());
    }
    return result;
}

Money Invoice::balance() const { return std::max(Money{0}, total() - credited_ - paid_); }
Money Invoice::refundDue() const { return std::max(Money{0}, paid_ - (total() - credited_)); }

Money Invoice::refundable(std::string_view sku, int quantity) const {
    const auto found = std::find_if(lines_.begin(), lines_.end(), [&](const InvoiceLine& line) {
        return line.sku == sku;
    });
    if (found == lines_.end()) {
        throw ReturnError("Returned medicine does not appear on the invoice");
    }
    return found->refundable(quantity);
}

bool Invoice::overdue(Day on) const { return due_ < on && balance() > 0; }

void Invoice::applyPayment(const Payment& payment) {
    payment.verify(*this);
    paid_ += payment.amount;
}

void Invoice::applyCredit(const CreditNote& credit) {
    credit.verify(*this);
    credited_ += credit.amount;
}

const std::string& Invoice::id() const noexcept { return id_; }
const std::string& Invoice::pharmacyId() const noexcept { return pharmacyId_; }
Day Invoice::issued() const noexcept { return issued_; }
Day Invoice::due() const noexcept { return due_; }
Money Invoice::credited() const noexcept { return credited_; }

ReceivableAccount::ReceivableAccount(std::string pharmacyId) : pharmacyId_(std::move(pharmacyId)) {
    if (pharmacyId_.empty()) {
        throw PaymentError("Receivable account needs a pharmacy");
    }
}

void ReceivableAccount::open(const Invoice& invoice) {
    if (invoice.pharmacyId() != pharmacyId_) {
        throw PaymentError("Invoice belongs to a different customer");
    }
    if (std::any_of(invoices_.begin(), invoices_.end(), [&](const Invoice& existing) {
            return existing.id() == invoice.id();
        })) {
        throw DuplicateError("Invoice already recorded");
    }
    addMoney(outstanding(), invoice.balance());
    invoices_.push_back(invoice);
}

void ReceivableAccount::pay(const Payment& payment) {
    if (std::any_of(payments_.begin(), payments_.end(), [&](const Payment& existing) {
            return existing.id == payment.id || existing.bankReference == payment.bankReference;
        })) {
        throw DuplicateError("Payment already recorded");
    }
    Invoice& current = editableInvoice(payment.invoiceId);
    auto next = current;
    next.applyPayment(payment);
    payments_.push_back(payment);
    current = std::move(next);
}

void ReceivableAccount::credit(const CreditNote& credit) {
    if (std::any_of(credits_.begin(), credits_.end(), [&](const CreditNote& existing) {
            return existing.id == credit.id || existing.returnId == credit.returnId;
        })) {
        throw DuplicateError("Return already credited");
    }
    Invoice& current = editableInvoice(credit.invoiceId);
    auto next = current;
    next.applyCredit(credit);
    credits_.push_back(credit);
    current = std::move(next);
}

Money ReceivableAccount::outstanding() const {
    Money result = 0;
    for (const Invoice& invoice : invoices_) {
        result = addMoney(result, invoice.balance());
    }
    return result;
}

Money ReceivableAccount::overdueTotal(Day on) const {
    Money result = 0;
    for (const Invoice& invoice : invoices_) {
        if (invoice.overdue(on)) {
            result = addMoney(result, invoice.balance());
        }
    }
    return result;
}

void ReceivableAccount::reportTo(SalesReport& report) const {
    for (const Invoice& invoice : invoices_) {
        report.include(invoice);
    }
    for (const CreditNote& credit : credits_) {
        report.include(credit);
    }
}

const Invoice& ReceivableAccount::invoice(std::string_view id) const {
    return requireInvoice(invoices_, id);
}

Invoice& ReceivableAccount::editableInvoice(std::string_view id) {
    return requireInvoice(invoices_, id);
}

bool ReturnLine::fits(const Shipment& shipment, int previouslyReturned) const {
    if (packs <= 0 || reason.empty() || previouslyReturned < 0) {
        return false;
    }
    const int shipped = shipment.parcel().packsFrom(batchCode, sku);
    return previouslyReturned <= shipped && packs <= shipped - previouslyReturned;
}

Money ReturnLine::creditFor(const Invoice& invoice) const { return invoice.refundable(sku, packs); }

ReturnRequest::ReturnRequest(std::string id, std::string shipmentId, std::string pharmacyId, Day filed)
    : id_(std::move(id)), shipmentId_(std::move(shipmentId)), pharmacyId_(std::move(pharmacyId)), filed_(filed) {
    if (id_.empty() || shipmentId_.empty() || pharmacyId_.empty()) {
        throw ReturnError("Return request needs a shipment and a customer");
    }
}

void ReturnRequest::add(const ReturnLine& line) {
    if (line.sku.empty() || line.batchCode.empty() || line.packs <= 0 || line.reason.empty()) {
        throw ReturnError("Invalid return line");
    }
    if (std::any_of(lines_.begin(), lines_.end(), [&](const ReturnLine& item) {
            return item.batchCode == line.batchCode;
        })) {
        throw DuplicateError("Batch already occurs in the return request");
    }
    lines_.push_back(line);
}

void ReturnRequest::verify(const Shipment& shipment, int returnDays) const {
    if (shipment.id() != shipmentId_ || shipment.pharmacy().id != pharmacyId_ || lines_.empty()
        || returnDays < 0 || !shipment.canReturnOn(filed_, returnDays)) {
        throw ReturnError("Return is outside its permitted window or does not match the shipment");
    }
    for (const ReturnLine& line : lines_) {
        if (!line.fits(shipment, 0)) {
            throw ReturnError("Returned batch or quantity differs from the shipment");
        }
    }
}

Money ReturnRequest::creditFor(const Invoice& invoice) const {
    Money result = 0;
    for (const ReturnLine& line : lines_) {
        result = addMoney(result, line.creditFor(invoice));
    }
    return result;
}

int ReturnRequest::packsFrom(std::string_view batchCode) const {
    const auto found = std::find_if(lines_.begin(), lines_.end(), [&](const ReturnLine& line) {
        return line.batchCode == batchCode;
    });
    return found == lines_.end() ? 0 : found->packs;
}

const std::string& ReturnRequest::id() const noexcept { return id_; }
const std::string& ReturnRequest::shipmentId() const noexcept { return shipmentId_; }
Day ReturnRequest::filed() const noexcept { return filed_; }
const std::vector<ReturnLine>& ReturnRequest::lines() const noexcept { return lines_; }

SalesReport::SalesReport(Day from, Day until) : from_(from), until_(until) {
    if (from > until) {
        throw ValidationError("Sales report period is reversed");
    }
}

void SalesReport::include(const Invoice& invoice) {
    if (from_ <= invoice.issued() && invoice.issued() <= until_) {
        const int count = addPacks(invoiceCount_, 1);
        gross_ = addMoney(gross_, invoice.total());
        invoiceCount_ = count;
    }
}

void SalesReport::include(const CreditNote& credit) {
    if (from_ <= credit.issued && credit.issued <= until_) {
        credits_ = addMoney(credits_, credit.amount);
    }
}

Money SalesReport::net() const noexcept { return gross_ - credits_; }
int SalesReport::invoiceCount() const noexcept { return invoiceCount_; }
Money SalesReport::gross() const noexcept { return gross_; }
Money SalesReport::credits() const noexcept { return credits_; }

} // namespace pharma
