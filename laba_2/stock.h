#pragma once

#include "catalog.h"

namespace pharma {

class Batch {
public:
    std::string code;
    std::string sku;
    std::string supplierId;
    Day produced;
    Day expires;
    int packs;
    Money unitCost;

    void validate() const;
    bool saleable(const Medicine& medicine, Day on) const;
    Money acquisitionCost(int quantity) const;
};

class WarehouseZone {
public:
    std::string code;
    TemperatureRange temperatures;
    int capacity;
    bool pickingAllowed;

    int freeSpace(int occupied) const;
    bool canStore(const Medicine& medicine, int quantity, int occupied) const;
};

class Inspection {
public:
    std::string batchCode;
    Day inspectedOn;
    int sampledTemperature;
    int checkedPacks;
    bool sealIntact;
    std::string inspector;

    void approve(const Batch& batch, const Medicine& medicine, Day received) const;
};

class PurchaseLine {
public:
    std::string sku;
    int packs;
    Money unitCost;

    Money amount() const;
    bool accepts(const Batch& batch) const;
};

class GoodsReceipt;

enum class PurchaseStatus { draft, submitted, received };

class PurchaseOrder {
public:
    PurchaseOrder(std::string id, Supplier supplier, Day placed);
    void add(const PurchaseLine& line);
    void submit(const SupplyAgreement& agreement, const Catalog& catalog);
    void complete(const GoodsReceipt& receipt);
    Money total() const;
    bool lateOn(Day received) const;

    const std::string& id() const noexcept;
    const Supplier& supplier() const noexcept;
    Day placed() const noexcept;
    PurchaseStatus status() const noexcept;
    const std::vector<PurchaseLine>& lines() const noexcept;

private:
    std::string id_;
    Supplier supplier_;
    Day placed_;
    Day due_;
    PurchaseStatus status_ = PurchaseStatus::draft;
    std::vector<PurchaseLine> lines_;
};

class ReceiptLine {
public:
    Batch batch;
    Inspection inspection;
    std::string zoneCode;

    void verify(const Catalog& catalog, Day received) const;
};

class GoodsReceipt {
public:
    GoodsReceipt(std::string id, std::string purchaseId, Day received);
    void add(const ReceiptLine& line);
    void match(const PurchaseOrder& order) const;
    Money totalCost() const;

    Day received() const noexcept;
    const std::vector<ReceiptLine>& lines() const noexcept;

private:
    std::string id_;
    std::string purchaseId_;
    Day received_;
    std::vector<ReceiptLine> lines_;
};

class RecallNotice {
public:
    std::string id;
    std::string sku;
    std::optional<std::string> batchCode;
    Day announced;
    std::string reason;

    void validate() const;
    bool applies(const Batch& batch, Day on) const;
};

class StockLot {
public:
    StockLot(Batch batch, std::string zoneCode);
    bool eligible(const Medicine& medicine, Day on) const;
    int available() const noexcept;
    void reserve(const Medicine& medicine, int packs, Day on);
    void release(int packs);
    void dispatch(const Medicine& medicine, int packs, Day on);
    bool block(const RecallNotice& notice, Day on);
    void moveTo(const WarehouseZone& zone, const Medicine& medicine, int occupied);
    void removeUnsold(int packs);

    const Batch& batch() const noexcept;
    const std::string& zoneCode() const noexcept;
    int onHand() const noexcept;
    int reserved() const noexcept;
    bool recalled() const noexcept;

private:
    Batch batch_;
    std::string zoneCode_;
    int onHand_;
    int reserved_ = 0;
    bool recalled_ = false;
};

class StockDemand {
public:
    std::string sku;
    int packs;

    void validate() const;
};

class Allocation {
public:
    std::string batchCode;
    std::string sku;
    std::string zoneCode;
    int packs;

    bool matches(const StockLot& lot) const;
};

class Reservation {
public:
    Reservation(std::string orderId, Day created, Day expires);
    void add(const Allocation& allocation);
    bool canShipOn(Day on) const;
    int totalPacks() const;

    const std::string& orderId() const noexcept;
    const std::vector<Allocation>& allocations() const noexcept;

private:
    std::string orderId_;
    Day created_;
    Day expires_;
    std::vector<Allocation> allocations_;
};

enum class WriteOffReason { expired, recalled, damaged };

class WriteOff {
public:
    std::string batchCode;
    int packs;
    WriteOffReason reason;
    Day recorded;
    std::string approvedBy;

    bool justifiedFor(const StockLot& lot) const;
    Money lossFor(const StockLot& lot) const;
};

class Inventory {
public:
    void addZone(const WarehouseZone& zone);
    void receive(const GoodsReceipt& receipt, const PurchaseOrder& order, const Catalog& catalog);
    int available(const Medicine& medicine, Day on) const;
    void reserve(std::string orderId, const std::vector<StockDemand>& demands,
                 const Catalog& catalog, Day on, Day until);
    void release(std::string_view orderId);
    void dispatch(std::string_view orderId, const Catalog& catalog, Day on);
    int applyRecall(const RecallNotice& notice, Day on);
    void moveLot(std::string_view batchCode, std::string_view zoneCode, const Catalog& catalog);
    Money writeOff(const WriteOff& record);

    const Reservation& reservation(std::string_view orderId) const;
    const StockLot& lot(std::string_view batchCode) const;

private:
    const WarehouseZone& zone(std::string_view code) const;
    int occupied(std::string_view zoneCode, const std::vector<StockLot>& lots) const;

    std::vector<WarehouseZone> zones_;
    std::vector<StockLot> lots_;
    std::vector<Reservation> reservations_;
    std::vector<RecallNotice> recalls_;
};

class ReorderRule {
public:
    std::string sku;
    int reorderPoint;
    int targetStock;
    int leadDays;

    int suggest(const Inventory& inventory, const Medicine& medicine, Day on) const;
    Day latestOrderDay(Day neededOn) const;
};

} // namespace pharma
