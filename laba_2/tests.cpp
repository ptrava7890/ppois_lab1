#include "example.h"

#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

using namespace pharma;
using example::january;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Error, typename Action>
void expect(Action action, const char* message) {
    try {
        action();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error(message);
}

SalesCompany configured() {
    SalesCompany company("Test distributor");
    example::configure(company);
    return company;
}

SalesCompany stocked() {
    auto company = configured();
    example::receiveStock(company);
    return company;
}

std::string dispatchExample(SalesCompany& company) {
    auto order = example::order(company);
    const auto agreement = example::customerAgreement();
    auto rx = example::prescriptions();
    company.reserve(order, agreement, january(6));
    return company.dispatch(order, agreement, example::plan(), rx);
}

ReturnRequest returnOf(std::string id, int packs, Day on) {
    ReturnRequest request(std::move(id), "SHP-1", "PH-1", on);
    request.add({"M-01", "A-EARLY", packs, "Packaging damage"});
    return request;
}

void validationAndCatalog() {
    auto company = configured();
    expect<ValidationError>([] { day(2026, 2, 29); }, "Invalid date was accepted");
    expect<ValidationError>([] { packCost(std::numeric_limits<Money>::max(), 2); }, "Money overflow was accepted");
    expect<NotFoundError>([&] { company.catalog().find("unknown"); }, "Unknown SKU was returned");
    expect<DuplicateError>([&] { company.catalog().add(company.catalog().find("M-01")); }, "Duplicate medicine accepted");
    expect<AuthorizationError>([&] { company.catalog().saleable("M-01", day(2027, 1, 1)); }, "Expired authorization accepted");
    check(company.catalog().expiringAuthorizations(day(2026, 12, 30), 2).size() == 2, "Expiry review incorrect");
    check(company.catalog().find("M-01").unitsIn(3) == 60, "Pack size conversion failed");
}

void pricingAndCreditLimit() {
    auto company = stocked();
    const auto& medicine = company.catalog().find("M-01");
    auto agreement = example::customerAgreement();
    check(company.prices().quote(medicine, 4, january(4), agreement) == 900, "Regular rate incorrect");
    check(company.prices().quote(medicine, 5, january(4), agreement) == 810, "Volume discount incorrect");
    check(company.prices().activeFor(medicine, january(4)).size() == 2, "Active price tiers missing");
    expect<DuplicateError>([&] {
        company.prices().add({"M-01", january(2), january(10), 1, 1050});
    }, "Overlapping price tier accepted");

    auto order = example::order(company);
    agreement.creditLimit = 100;
    expect<PaymentError>([&] { company.reserve(order, agreement, january(6)); }, "Credit limit ignored");
    check(order.status() == SalesStatus::draft && company.inventory().lot("A-EARLY").reserved() == 0,
          "Credit failure committed a reservation");
}

void purchaseAgreementAndReceiptMatching() {
    auto company = configured();
    PurchaseOrder purchase("PO-1", example::supplier(), january(2));
    purchase.add({"M-01", 12, 500});
    auto agreement = example::supplyAgreement();
    agreement.supplierId = "other";
    expect<PurchaseError>([&] { purchase.submit(agreement, company.catalog()); }, "Wrong agreement accepted");
    check(purchase.status() == PurchaseStatus::draft, "Rejected purchase changed status");

    purchase = example::purchase(company);
    const GoodsReceipt partial("partial", purchase.id(), january(3));
    expect<PurchaseError>([&] { company.receive(purchase, partial); }, "Incomplete receipt accepted");
    expect<OrderStateError>([&] { purchase.add({"M-02", 3, 800}); }, "Submitted purchase changed");
    check(example::supplyAgreement().onTime(january(2), january(5)), "Purchase delivery deadline calculation failed");
    check(purchase.lateOn(january(6)), "Late purchase was not detected");
    company.receive(purchase, example::receipt());
    check(purchase.status() == PurchaseStatus::received && purchase.total() == 10000, "Purchase receipt failed");
}

void receiptRollbackAndWarehousing() {
    auto company = configured();
    auto purchase = example::purchase(company);
    expect<QualityError>([&] { company.receive(purchase, example::receipt(false)); }, "Broken incoming seal accepted");
    expect<NotFoundError>([&] { company.inventory().lot("A-EARLY"); }, "Earlier lot committed on failed receipt");
    expect<StorageError>([&] { company.receive(purchase, example::receipt(true, "COLD")); }, "Wrong storage temperature accepted");
    check(purchase.status() == PurchaseStatus::submitted, "Failed receipt closed the purchase");
    company.receive(purchase, example::receipt(true, "HOLD"));
    const auto& medicine = company.catalog().find("M-02");
    check(company.inventory().available(medicine, january(4)) == 0, "Hold zone exposed stock to sales");
    company.inventory().moveLot("B-01", "A1", company.catalog());
    check(company.inventory().available(medicine, january(4)) == 5, "Relocated lot did not become saleable");
}

void fefoRollbackAndCancellation() {
    auto company = stocked();
    auto tooLarge = example::order(company);
    company.reserve(tooLarge, example::customerAgreement(), january(6));
    const auto& allocated = company.inventory().reservation(tooLarge.id()).allocations();
    check(allocated.size() == 3 && allocated[0].batchCode == "A-EARLY" && allocated[0].packs == 5
          && allocated[1].batchCode == "A-LATE" && allocated[1].packs == 1, "FEFO allocation incorrect");

    SalesOrder shortOrder("SO-2", example::pharmacy(), january(4));
    const auto agreement = example::customerAgreement();
    shortOrder.add("M-01", 1, std::nullopt, company.catalog(), company.prices(), agreement);
    shortOrder.add("M-02", 4, "RX-1", company.catalog(), company.prices(), agreement);
    expect<StockError>([&] { company.reserve(shortOrder, agreement, january(6)); }, "Oversold a reserved lot");
    check(company.inventory().lot("A-LATE").reserved() == 1 && shortOrder.status() == SalesStatus::draft,
          "Earlier line was committed on insufficient stock");
    company.cancel(tooLarge);
    check(company.inventory().lot("A-EARLY").reserved() == 0 && tooLarge.status() == SalesStatus::cancelled,
          "Cancellation did not release stock");
    company.reserve(shortOrder, agreement, january(6));
    const ReorderRule reorder{"M-02", 2, 8, 3};
    check(reorder.suggest(company.inventory(), company.catalog().find("M-02"), january(4)) == 7,
          "Reorder calculation ignored reservations");
    check(reorder.latestOrderDay(january(9)) == january(6), "Reorder lead time incorrect");
}

void recallAndWriteOff() {
    auto company = stocked();
    auto order = example::order(company);
    const auto agreement = example::customerAgreement();
    auto rx = example::prescriptions();
    company.reserve(order, agreement, january(6));
    const RecallNotice notice{"RECALL-A", "M-01", "A-EARLY", january(5), "Batch investigation"};
    check(company.inventory().applyRecall(notice, january(5)) == 1, "Recall did not block the affected lot");
    expect<StockError>([&] { company.dispatch(order, agreement, example::plan(), rx); }, "Recalled stock was dispatched");
    check(order.status() == SalesStatus::reserved && rx.front().remainingPacks() == 4,
          "Failed dispatch consumed a prescription or changed the order");
    expect<NotFoundError>([&] { company.account("PH-1"); }, "Failed dispatch posted an invoice");
    const WriteOff record{"A-EARLY", 5, WriteOffReason::recalled, january(5), "Warehouse manager"};
    expect<StockError>([&] { company.inventory().writeOff(record); }, "Write-off consumed reserved packs");
    company.cancel(order);
    check(company.inventory().writeOff(record) == 2500 && company.inventory().lot("A-EARLY").onHand() == 0,
          "Recall write-off valuation or stock count incorrect");

    auto pending = configured();
    pending.inventory().applyRecall({"RECALL-B", "M-02", std::nullopt, january(2), "Quality review"}, january(2));
    example::receiveStock(pending);
    check(pending.inventory().lot("B-01").recalled(), "Incoming stock ignored an existing recall");
}

void prescriptionAndDispatch() {
    auto company = stocked();
    const auto agreement = example::customerAgreement();
    auto order = example::order(company);
    company.reserve(order, agreement, january(6));
    std::vector<Prescription> expired{Prescription("RX-1", "PH-1", "M-02", january(1), january(4), 4)};
    expect<PrescriptionError>([&] { company.dispatch(order, agreement, example::plan(), expired); }, "Expired prescription accepted");
    auto rx = example::prescriptions();
    auto small = example::plan();
    small.vehicle.capacity = 7;
    expect<DeliveryError>([&] { company.dispatch(order, agreement, small, rx); }, "Under-capacity vehicle accepted");
    check(rx.front().remainingPacks() == 4 && company.inventory().lot("B-01").onHand() == 5,
          "Rejected dispatch changed stock or prescription");
    check(company.dispatch(order, agreement, example::plan(), rx) == "INV-SO-1", "Dispatch did not issue invoice");
    check(order.status() == SalesStatus::dispatched && rx.front().remainingPacks() == 2,
          "Successful dispatch did not close the order or debit prescription");
    check(company.inventory().lot("B-01").onHand() == 3, "Dispatch did not decrease physical stock");
}

void deliveryProofAndTemperature() {
    auto company = stocked();
    dispatchExample(company);
    expect<DeliveryError>([&] { company.deliver("SHP-1", example::proof()); }, "Delivery passed without observations");
    company.recordTemperature("SHP-1", {january(5), 480, 19, "P-1"});
    expect<DeliveryError>([&] { company.recordTemperature("SHP-1", {january(5), 479, 19, "P-1"}); },
                          "Out-of-order reading accepted");
    company.recordTemperature("SHP-1", {january(6), 540, 30, "P-1"});
    expect<DeliveryError>([&] { company.deliver("SHP-1", example::proof()); }, "Temperature excursion accepted");
    check(!company.shipment("SHP-1").delivered() && company.deliveryReport(january(1), january(31)).excursions() == 1,
          "Temperature failure or report incorrect");

    auto late = stocked();
    dispatchExample(late);
    late.recordTemperature("SHP-1", {january(5), 500, 19, "P-1"});
    late.recordTemperature("SHP-1", {january(7), 500, 20, "P-1"});
    late.deliver("SHP-1", example::proof("SHP-1", january(7)));
    check(late.shipment("SHP-1").late() && late.deliveryReport(january(1), january(31)).onTimePercent() == 0.0,
          "Late delivery reporting failed");
}

void paymentsReturnsAndReporting() {
    auto company = stocked();
    const std::string invoiceId = dispatchExample(company);
    const auto& account = company.account("PH-1");
    check(account.invoice(invoiceId).total() == 7560 && account.overdueTotal(january(16)) == 7560,
          "Invoice total or overdue balance incorrect");
    expect<PaymentError>([&] { company.postPayment("PH-1", {"OVER", invoiceId, 7561, january(7), "OVER"}); },
                         "Overpayment accepted");
    const Payment payment{"PAY", invoiceId, 7560, january(7), "BANK"};
    company.postPayment("PH-1", payment);
    expect<DuplicateError>([&] { company.postPayment("PH-1", payment); }, "Duplicate payment accepted");
    expect<ReturnError>([&] { company.acceptReturn(returnOf("EARLY", 1, january(6)), 14); }, "Undelivered return accepted");
    example::deliver(company);
    check(company.deliveryReport(january(1), january(31)).onTimePercent() == 100.0, "On-time delivery reporting failed");
    expect<ReturnError>([&] { company.acceptReturn(returnOf("LATE", 1, january(21)), 14); }, "Late return accepted");
    auto request = returnOf("R1", 3, january(8));
    check(company.acceptReturn(request, 14).amount == 2430, "First credit incorrect");
    expect<DuplicateError>([&] { company.acceptReturn(request, 14); }, "Return credited twice");
    expect<ReturnError>([&] { company.acceptReturn(returnOf("R2", 3, january(8)), 14); }, "Cumulative excess return accepted");
    check(company.acceptReturn(returnOf("R3", 2, january(8)), 14).amount == 1620, "Second credit incorrect");
    check(account.outstanding() == 0 && account.invoice(invoiceId).refundDue() == 4050, "Refund not recognized");
    const auto report = company.salesReport(january(1), january(31));
    check(report.invoiceCount() == 1 && report.gross() == 7560 && report.credits() == 4050 && report.net() == 3510,
          "Sales totals or credit report incorrect");
}

void dispatchQuoteAndStateRules() {
    auto company = stocked();
    const auto agreement = example::customerAgreement();
    auto order = example::order(company);
    auto rx = example::prescriptions();
    const auto plan = example::plan();
    expect<OrderStateError>([&] { company.dispatch(order, agreement, plan, rx); }, "Unreserved sales order dispatched");
    company.reserve(order, agreement, january(4));
    expect<StockError>([&] { company.dispatch(order, agreement, plan, rx); }, "Expired reservation was dispatched");
    company.cancel(order);
    order = example::order(company, "quote-order");
    company.reserve(order, agreement, january(6));
    const Parcel parcel("parcel", "seal", company.inventory().reservation(order.id()), company.catalog());
    const DeliveryQuote quote{"CAR-1", "ROUTE-1", january(5), 100, 25};
    check(quote.amountFor(plan, parcel) == 300 && plan.route.stopsIn("Minsk") == 1,
          "Delivery quote or route planning incorrect");
}

} // namespace

int main() {
    using Test = std::pair<const char*, void (*)()>;
    const Test tests[]{
        {"validation and catalogue", validationAndCatalog},
        {"pricing and credit limit", pricingAndCreditLimit},
        {"purchase and receipt matching", purchaseAgreementAndReceiptMatching},
        {"receipt rollback and warehousing", receiptRollbackAndWarehousing},
        {"FEFO, rollback and cancellation", fefoRollbackAndCancellation},
        {"recall and write-off", recallAndWriteOff},
        {"prescription and dispatch", prescriptionAndDispatch},
        {"delivery proof and temperature", deliveryProofAndTemperature},
        {"payments, returns and reporting", paymentsReturnsAndReporting},
        {"dispatch quote and state rules", dispatchQuoteAndStateRules},
    };
    for (const auto& [name, run] : tests) {
        try {
            run();
            std::cout << "OK: " << name << '\n';
        } catch (const std::exception& error) {
            std::cerr << "FAIL: " << name << ": " << error.what() << '\n';
            return 1;
        }
    }
    std::cout << std::size(tests) << " scenarios passed\n";
    return 0;
}
