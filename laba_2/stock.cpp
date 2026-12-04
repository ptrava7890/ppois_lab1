#include "stock.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace pharma {
namespace {

template <typename Lots>
auto findLot(Lots& lots, std::string_view code) {
    return std::find_if(lots.begin(), lots.end(), [&](const StockLot& lot) {
        return lot.batch().code == code;
    });
}

template <typename Lots>
auto& requireLot(Lots& lots, std::string_view code) {
    const auto found = findLot(lots, code);
    if (found == lots.end()) {
        throw NotFoundError("Batch not found: " + std::string(code));
    }
    return *found;
}

} // namespace

void Batch::validate() const {
    if (code.empty() || sku.empty() || supplierId.empty() || produced > expires || packs <= 0 || unitCost <= 0) {
        throw ValidationError("Invalid batch data");
    }
}

bool Batch::saleable(const Medicine& medicine, Day on) const {
    return sku == medicine.sku && produced <= on && medicine.sellableOn(expires, on);
}

Money Batch::acquisitionCost(int quantity) const {
    if (quantity > packs) {
        throw ValidationError("Quantity exceeds the batch's initial size");
    }
    return packCost(unitCost, quantity);
}

int WarehouseZone::freeSpace(int occupied) const {
    if (capacity <= 0 || occupied < 0 || occupied > capacity) {
        throw StorageError("Invalid warehouse capacity or occupancy");
    }
    return capacity - occupied;
}

bool WarehouseZone::canStore(const Medicine& medicine, int quantity, int occupied) const {
    return quantity > 0 && quantity <= freeSpace(occupied) && medicine.acceptsStorage(temperatures);
}

void Inspection::approve(const Batch& batch, const Medicine& medicine, Day received) const {
    if (batch.code != batchCode || inspectedOn != received || inspector.empty() || !sealIntact
        || checkedPacks <= 0 || checkedPacks > batch.packs || !medicine.storage.contains(sampledTemperature)
        || !batch.saleable(medicine, received)) {
        throw QualityError("Incoming inspection failed for batch " + batch.code);
    }
}

Money PurchaseLine::amount() const {
    if (sku.empty() || unitCost <= 0) {
        throw PurchaseError("Purchase line must have an SKU and positive cost");
    }
    return packCost(unitCost, packs);
}

bool PurchaseLine::accepts(const Batch& batch) const {
    return sku == batch.sku && unitCost == batch.unitCost && batch.packs > 0 && batch.packs <= packs;
}

PurchaseOrder::PurchaseOrder(std::string id, Supplier supplier, Day placed)
    : id_(std::move(id)), supplier_(std::move(supplier)), placed_(placed), due_(placed) {
    if (id_.empty()) {
        throw PurchaseError("Purchase order needs an identifier");
    }
}

void PurchaseOrder::add(const PurchaseLine& line) {
    if (status_ != PurchaseStatus::draft) {
        throw OrderStateError("Only draft purchases can be changed");
    }
    line.amount();
    if (std::any_of(lines_.begin(), lines_.end(), [&](const PurchaseLine& existing) {
            return existing.sku == line.sku;
        })) {
        throw DuplicateError("SKU already exists in this purchase");
    }
    lines_.push_back(line);
}

void PurchaseOrder::submit(const SupplyAgreement& agreement, const Catalog& catalog) {
    if (status_ != PurchaseStatus::draft || lines_.empty()) {
        throw OrderStateError("A purchase must be a nonempty draft before submission");
    }
    for (const PurchaseLine& line : lines_) {
        const Medicine& medicine = catalog.saleable(line.sku, placed_);
        if (!agreement.permits(supplier_, medicine, line.packs, placed_)) {
            throw PurchaseError("Supplier agreement does not cover " + line.sku);
        }
    }
    total();
    due_ = agreement.deliveryDeadline(placed_);
    status_ = PurchaseStatus::submitted;
}

void PurchaseOrder::complete(const GoodsReceipt& receipt) {
    receipt.match(*this);
    status_ = PurchaseStatus::received;
}

Money PurchaseOrder::total() const {
    Money result = 0;
    for (const PurchaseLine& line : lines_) {
        result = addMoney(result, line.amount());
    }
    return result;
}

bool PurchaseOrder::lateOn(Day received) const {
    return status_ != PurchaseStatus::draft && due_ < received;
}

const std::string& PurchaseOrder::id() const noexcept { return id_; }
const Supplier& PurchaseOrder::supplier() const noexcept { return supplier_; }
Day PurchaseOrder::placed() const noexcept { return placed_; }
PurchaseStatus PurchaseOrder::status() const noexcept { return status_; }
const std::vector<PurchaseLine>& PurchaseOrder::lines() const noexcept { return lines_; }

void ReceiptLine::verify(const Catalog& catalog, Day received) const {
    batch.validate();
    const Medicine& medicine = catalog.saleable(batch.sku, received);
    inspection.approve(batch, medicine, received);
    if (zoneCode.empty()) {
        throw StorageError("Receipt line needs a destination zone");
    }
}

GoodsReceipt::GoodsReceipt(std::string id, std::string purchaseId, Day received)
    : id_(std::move(id)), purchaseId_(std::move(purchaseId)), received_(received) {
    if (id_.empty() || purchaseId_.empty()) {
        throw PurchaseError("Receipt needs identifiers for itself and its purchase");
    }
}

void GoodsReceipt::add(const ReceiptLine& line) {
    line.batch.validate();
    if (std::any_of(lines_.begin(), lines_.end(), [&](const ReceiptLine& other) {
            return other.batch.code == line.batch.code;
        })) {
        throw DuplicateError("Batch occurs twice in the receipt");
    }
    lines_.push_back(line);
}

void GoodsReceipt::match(const PurchaseOrder& order) const {
    if (order.status() != PurchaseStatus::submitted || order.id() != purchaseId_ || received_ < order.placed()) {
        throw PurchaseError("Receipt does not match an open purchase");
    }
    const auto& purchaseLines = order.lines();
    std::vector<int> quantities(purchaseLines.size());
    for (const ReceiptLine& line : lines_) {
        const Batch& batch = line.batch;
        const auto found = std::find_if(purchaseLines.begin(), purchaseLines.end(), [&](const PurchaseLine& item) {
            return item.accepts(batch);
        });
        if (found == purchaseLines.end() || batch.supplierId != order.supplier().id) {
            throw PurchaseError("Unexpected batch in receipt: " + batch.code);
        }
        auto& quantity = quantities[static_cast<std::size_t>(found - purchaseLines.begin())];
        quantity = addPacks(quantity, batch.packs);
    }
    for (std::size_t index = 0; index < purchaseLines.size(); ++index) {
        if (quantities[index] != purchaseLines[index].packs) {
            throw PurchaseError("Receipt quantity does not match the purchase");
        }
    }
}

Money GoodsReceipt::totalCost() const {
    Money result = 0;
    for (const ReceiptLine& line : lines_) {
        result = addMoney(result, line.batch.acquisitionCost(line.batch.packs));
    }
    return result;
}

Day GoodsReceipt::received() const noexcept { return received_; }
const std::vector<ReceiptLine>& GoodsReceipt::lines() const noexcept { return lines_; }

void RecallNotice::validate() const {
    if (id.empty() || sku.empty() || reason.empty() || (batchCode && batchCode->empty())) {
        throw ValidationError("Recall notice needs a product, reason and identifier");
    }
}

bool RecallNotice::applies(const Batch& batch, Day on) const {
    return announced <= on && sku == batch.sku && (!batchCode || *batchCode == batch.code);
}

StockLot::StockLot(Batch batch, std::string zoneCode)
    : batch_(std::move(batch)), zoneCode_(std::move(zoneCode)), onHand_(batch_.packs) {
    batch_.validate();
    if (zoneCode_.empty()) {
        throw StorageError("Stock lot needs a zone");
    }
}

bool StockLot::eligible(const Medicine& medicine, Day on) const {
    return !recalled_ && batch_.saleable(medicine, on);
}

int StockLot::available() const noexcept { return recalled_ ? 0 : onHand_ - reserved_; }

void StockLot::reserve(const Medicine& medicine, int packs, Day on) {
    if (!eligible(medicine, on) || packs <= 0 || packs > available()) {
        throw StockError("Insufficient saleable stock in batch " + batch_.code);
    }
    reserved_ += packs;
}

void StockLot::release(int packs) {
    if (packs <= 0 || packs > reserved_) {
        throw StockError("Quantity exceeds reserved stock");
    }
    reserved_ -= packs;
}

void StockLot::dispatch(const Medicine& medicine, int packs, Day on) {
    if (!eligible(medicine, on)) {
        throw StockError("Batch is no longer saleable: " + batch_.code);
    }
    release(packs);
    onHand_ -= packs;
}

bool StockLot::block(const RecallNotice& notice, Day on) {
    if (recalled_ || !notice.applies(batch_, on)) {
        return false;
    }
    recalled_ = true;
    return true;
}

void StockLot::moveTo(const WarehouseZone& zone, const Medicine& medicine, int occupied) {
    if (reserved_ != 0 || batch_.sku != medicine.sku || !zone.canStore(medicine, onHand_, occupied)) {
        throw StorageError("Batch cannot be relocated to zone " + zone.code);
    }
    zoneCode_ = zone.code;
}

void StockLot::removeUnsold(int packs) {
    if (packs <= 0 || packs > onHand_ - reserved_) {
        throw StockError("Write-off would consume reserved or missing stock");
    }
    onHand_ -= packs;
}

const Batch& StockLot::batch() const noexcept { return batch_; }
const std::string& StockLot::zoneCode() const noexcept { return zoneCode_; }
int StockLot::onHand() const noexcept { return onHand_; }
int StockLot::reserved() const noexcept { return reserved_; }
bool StockLot::recalled() const noexcept { return recalled_; }

void StockDemand::validate() const {
    if (sku.empty() || packs <= 0) {
        throw ValidationError("Stock demand needs a product and a positive quantity");
    }
}

bool Allocation::matches(const StockLot& lot) const {
    return batchCode == lot.batch().code && sku == lot.batch().sku && zoneCode == lot.zoneCode();
}

Reservation::Reservation(std::string orderId, Day created, Day expires)
    : orderId_(std::move(orderId)), created_(created), expires_(expires) {
    if (orderId_.empty() || expires_ < created_) {
        throw ValidationError("Invalid reservation identifier or period");
    }
}

void Reservation::add(const Allocation& allocation) {
    if (allocation.packs <= 0 || allocation.batchCode.empty() || allocation.sku.empty() || allocation.zoneCode.empty()) {
        throw ValidationError("Invalid stock allocation");
    }
    const auto found = std::find_if(allocations_.begin(), allocations_.end(), [&](const Allocation& entry) {
        return entry.batchCode == allocation.batchCode;
    });
    if (found == allocations_.end()) {
        allocations_.push_back(allocation);
    } else {
        if (found->sku != allocation.sku || found->zoneCode != allocation.zoneCode) {
            throw StockError("Conflicting allocation for a single batch");
        }
        found->packs = addPacks(found->packs, allocation.packs);
    }
}

bool Reservation::canShipOn(Day on) const {
    return !allocations_.empty() && created_ <= on && on <= expires_;
}

int Reservation::totalPacks() const {
    int total = 0;
    for (const Allocation& allocation : allocations_) {
        total = addPacks(total, allocation.packs);
    }
    return total;
}

const std::string& Reservation::orderId() const noexcept { return orderId_; }
const std::vector<Allocation>& Reservation::allocations() const noexcept { return allocations_; }

bool WriteOff::justifiedFor(const StockLot& lot) const {
    if (batchCode != lot.batch().code || approvedBy.empty() || recorded < lot.batch().produced
        || packs <= 0 || packs > lot.onHand() - lot.reserved()) {
        return false;
    }
    switch (reason) {
        case WriteOffReason::expired: return lot.batch().expires < recorded;
        case WriteOffReason::recalled: return lot.recalled();
        case WriteOffReason::damaged: return true;
    }
    return false;
}

Money WriteOff::lossFor(const StockLot& lot) const {
    if (!justifiedFor(lot)) {
        throw StockError("Stock write-off is not justified for this lot");
    }
    return lot.batch().acquisitionCost(packs);
}

void Inventory::addZone(const WarehouseZone& zone) {
    zone.freeSpace(0);
    if (zone.code.empty()) {
        throw StorageError("Warehouse zone needs a code");
    }
    if (std::any_of(zones_.begin(), zones_.end(), [&](const WarehouseZone& existing) {
            return existing.code == zone.code;
        })) {
        throw DuplicateError("Warehouse zone code already exists");
    }
    zones_.push_back(zone);
}

void Inventory::receive(const GoodsReceipt& receipt, const PurchaseOrder& order, const Catalog& catalog) {
    receipt.match(order);
    auto next = lots_;
    for (const ReceiptLine& line : receipt.lines()) {
        line.verify(catalog, receipt.received());
        if (findLot(next, line.batch.code) != next.end()) {
            throw DuplicateError("Batch already exists in inventory");
        }
        const WarehouseZone& destination = zone(line.zoneCode);
        const Medicine& medicine = catalog.find(line.batch.sku);
        if (!destination.canStore(medicine, line.batch.packs, occupied(line.zoneCode, next))) {
            throw StorageError("Cannot store batch " + line.batch.code + " in " + destination.code);
        }
        next.emplace_back(line.batch, line.zoneCode);
        for (const RecallNotice& notice : recalls_) {
            next.back().block(notice, std::max(receipt.received(), notice.announced));
        }
    }
    lots_.swap(next);
}

int Inventory::available(const Medicine& medicine, Day on) const {
    int result = 0;
    for (const StockLot& lot : lots_) {
        if (lot.eligible(medicine, on) && zone(lot.zoneCode()).pickingAllowed) {
            result = addPacks(result, lot.available());
        }
    }
    return result;
}

void Inventory::reserve(std::string orderId, const std::vector<StockDemand>& demands,
                        const Catalog& catalog, Day on, Day until) {
    if (demands.empty()) {
        throw StockError("Cannot reserve an empty order");
    }
    if (std::any_of(reservations_.begin(), reservations_.end(), [&](const Reservation& existing) {
            return existing.orderId() == orderId;
        })) {
        throw DuplicateError("Order already has a stock reservation");
    }
    Reservation result(std::move(orderId), on, until);
    auto next = lots_;
    std::sort(next.begin(), next.end(), [](const StockLot& a, const StockLot& b) {
        return std::tie(a.batch().expires, a.batch().code) < std::tie(b.batch().expires, b.batch().code);
    });
    for (const StockDemand& demand : demands) {
        demand.validate();
        const Medicine& medicine = catalog.saleable(demand.sku, on);
        int remaining = demand.packs;
        for (StockLot& lot : next) {
            if (remaining == 0) {
                break;
            }
            const int quantity = std::min(remaining, lot.available());
            if (quantity > 0 && lot.eligible(medicine, on) && zone(lot.zoneCode()).pickingAllowed) {
                lot.reserve(medicine, quantity, on);
                result.add({lot.batch().code, demand.sku, lot.zoneCode(), quantity});
                remaining -= quantity;
            }
        }
        if (remaining != 0) {
            throw StockError("Not enough stock for " + demand.sku);
        }
    }
    result.totalPacks();
    reservations_.push_back(std::move(result));
    lots_.swap(next);
}

void Inventory::release(std::string_view orderId) {
    const std::string orderKey(orderId);
    const auto& held = reservation(orderId);
    auto next = lots_;
    for (const Allocation& allocation : held.allocations()) {
        requireLot(next, allocation.batchCode).release(allocation.packs);
    }
    lots_.swap(next);
    std::erase_if(reservations_, [&](const Reservation& entry) { return entry.orderId() == orderKey; });
}

void Inventory::dispatch(std::string_view orderId, const Catalog& catalog, Day on) {
    const std::string orderKey(orderId);
    const auto& held = reservation(orderId);
    if (!held.canShipOn(on)) {
        throw StockError("Stock reservation is outside its shipping window");
    }
    auto next = lots_;
    for (const Allocation& allocation : held.allocations()) {
        StockLot& lot = requireLot(next, allocation.batchCode);
        if (!allocation.matches(lot) || !zone(lot.zoneCode()).pickingAllowed) {
            throw StockError("Allocated stock is unavailable for dispatch");
        }
        lot.dispatch(catalog.saleable(allocation.sku, on), allocation.packs, on);
    }
    lots_.swap(next);
    std::erase_if(reservations_, [&](const Reservation& entry) { return entry.orderId() == orderKey; });
}

int Inventory::applyRecall(const RecallNotice& notice, Day on) {
    notice.validate();
    if (on < notice.announced) {
        throw ValidationError("Recall cannot be registered before its announcement");
    }
    if (std::any_of(recalls_.begin(), recalls_.end(), [&](const RecallNotice& existing) {
            return existing.id == notice.id;
        })) {
        throw DuplicateError("Recall notice was already registered");
    }
    recalls_.push_back(notice);
    int blocked = 0;
    for (StockLot& lot : lots_) {
        if (lot.block(notice, on)) {
            ++blocked;
        }
    }
    return blocked;
}

void Inventory::moveLot(std::string_view batchCode, std::string_view zoneCode, const Catalog& catalog) {
    StockLot& lot = requireLot(lots_, batchCode);
    const WarehouseZone& destination = zone(zoneCode);
    if (lot.zoneCode() != zoneCode) {
        lot.moveTo(destination, catalog.find(lot.batch().sku), occupied(zoneCode, lots_));
    }
}

Money Inventory::writeOff(const WriteOff& record) {
    StockLot& lot = requireLot(lots_, record.batchCode);
    const Money loss = record.lossFor(lot);
    lot.removeUnsold(record.packs);
    return loss;
}

const Reservation& Inventory::reservation(std::string_view orderId) const {
    const auto found = std::find_if(reservations_.begin(), reservations_.end(), [&](const Reservation& entry) {
        return entry.orderId() == orderId;
    });
    if (found == reservations_.end()) {
        throw NotFoundError("Stock reservation not found");
    }
    return *found;
}

const StockLot& Inventory::lot(std::string_view batchCode) const { return requireLot(lots_, batchCode); }

const WarehouseZone& Inventory::zone(std::string_view code) const {
    const auto found = std::find_if(zones_.begin(), zones_.end(), [&](const WarehouseZone& entry) {
        return entry.code == code;
    });
    if (found == zones_.end()) {
        throw StorageError("Warehouse zone not found: " + std::string(code));
    }
    return *found;
}

int Inventory::occupied(std::string_view zoneCode, const std::vector<StockLot>& lots) const {
    int result = 0;
    for (const StockLot& lot : lots) {
        if (lot.zoneCode() == zoneCode) {
            result = addPacks(result, lot.onHand());
        }
    }
    return result;
}

int ReorderRule::suggest(const Inventory& inventory, const Medicine& medicine, Day on) const {
    if (sku != medicine.sku || reorderPoint < 0 || targetStock < reorderPoint) {
        throw ValidationError("Invalid reorder rule");
    }
    const int stock = inventory.available(medicine, on);
    return stock <= reorderPoint ? targetStock - stock : 0;
}

Day ReorderRule::latestOrderDay(Day neededOn) const {
    if (leadDays < 0) {
        throw ValidationError("Lead time cannot be negative");
    }
    return neededOn - std::chrono::days{leadDays};
}

} // namespace pharma
