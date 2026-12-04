#include "example.h"

#include <iostream>

int main() {
    using namespace pharma;

    try {
        SalesCompany company("MedSupply");
        example::configure(company);
        auto purchase = example::purchase(company);
        const auto receipt = example::receipt();
        company.receive(purchase, receipt);
        std::cout << company.name() << " received stock worth " << receipt.totalCost() << " kopecks\n";

        auto order = example::order(company);
        const auto agreement = example::customerAgreement();
        auto prescriptions = example::prescriptions();
        const auto plan = example::plan();
        company.reserve(order, agreement, example::january(6));
        for (const Allocation& item : company.inventory().reservation(order.id()).allocations()) {
            std::cout << "Reserved " << item.packs << " pack(s) from batch " << item.batchCode << '\n';
        }

        const auto invoiceId = company.dispatch(order, agreement, plan, prescriptions);
        example::deliver(company);
        std::cout << "Delivered shipment " << plan.shipmentId << ", invoice " << invoiceId
                  << ": " << order.total() << " kopecks\n";
        company.postPayment("PH-1", {"PAY-1", invoiceId, 3000, example::january(7), "BANK-1"});

        ReturnRequest request("RET-1", plan.shipmentId, "PH-1", example::january(8));
        request.add({"M-01", "A-EARLY", 1, "Packaging damage"});
        const auto credit = company.acceptReturn(request, 14);
        const auto report = company.salesReport(example::january(1), example::january(31));
        std::cout << "Return credit: " << credit.amount << " kopecks\n"
                  << "Outstanding balance: " << company.account("PH-1").outstanding() << " kopecks\n"
                  << "Net sales in January: " << report.net() << " kopecks\n";
        return 0;
    } catch (const PharmaError& error) {
        std::cerr << "Operation failed: " << error.what() << '\n';
        return 1;
    }
}
