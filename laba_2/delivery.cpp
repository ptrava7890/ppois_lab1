#include "delivery.h"

#include <algorithm>
#include <tuple>
#include <utility>

namespace pharma {
namespace {

TemperatureRange commonStorage(const std::vector<Allocation>& contents, const Catalog& catalog) {
    if (contents.empty()) {
        throw DeliveryError("A parcel needs at least one allocated batch");
    }
    TemperatureRange result = catalog.find(contents.front().sku).storage;
    for (const Allocation& item : contents) {
        const auto compatible = result.intersection(catalog.find(item.sku).storage);
        if (!compatible) {
            throw DeliveryError("Parcel contains incompatible temperature requirements");
        }
        result = *compatible;
    }
    return result;
}

} // namespace

bool Carrier::approvedOn(Day on) const {
    return !id.empty() && !name.empty() && dispatcher.reachable() && on <= approvedUntil;
}

bool Courier::qualifiesFor(const Carrier& carrier, Day on) const {
    return !id.empty() && !name.empty() && contact.reachable() && carrierId == carrier.id
        && carrier.approvedOn(on) && on <= trainingUntil;
}

bool Vehicle::canCarry(const Carrier& carrier, const Parcel& parcel, Day on) const {
    return !plate.empty() && carrierId == carrier.id && carrier.approvedOn(on) && on <= inspectionUntil
        && parcel.totalPacks() <= capacity && parcel.acceptedRange().covers(compartment);
}

void RouteStop::validate() const {
    if (pharmacyId.empty() || !destination.deliverable() || earliest > latest) {
        throw DeliveryError("Invalid route stop");
    }
}

bool RouteStop::matches(const Pharmacy& pharmacy) const {
    return pharmacyId == pharmacy.id && destination.sameLocation(pharmacy.address);
}

bool RouteStop::inWindow(Day on) const { return earliest <= on && on <= latest; }

DeliveryRoute::DeliveryRoute(std::string id, Address origin) : id_(std::move(id)), origin_(std::move(origin)) {
    if (id_.empty() || !origin_.deliverable()) {
        throw DeliveryError("Route needs an identifier and a valid dispatch address");
    }
}

void DeliveryRoute::add(const RouteStop& stop) {
    stop.validate();
    if (std::any_of(stops_.begin(), stops_.end(), [&](const RouteStop& other) {
            return other.pharmacyId == stop.pharmacyId;
        })) {
        throw DuplicateError("Pharmacy already has a stop on the route");
    }
    if (!stops_.empty() && stops_.back().earliest > stop.earliest) {
        throw DeliveryError("Route stops must be added in scheduled order");
    }
    stops_.push_back(stop);
}

const RouteStop& DeliveryRoute::stopFor(const Pharmacy& pharmacy) const {
    const auto found = std::find_if(stops_.begin(), stops_.end(), [&](const RouteStop& candidate) {
        return candidate.matches(pharmacy);
    });
    if (found == stops_.end()) {
        throw DeliveryError("Route has no stop for this pharmacy address");
    }
    return *found;
}

bool DeliveryRoute::canDepartFor(const Pharmacy& pharmacy, Day departure) const {
    return std::any_of(stops_.begin(), stops_.end(), [&](const RouteStop& stop) {
        return stop.matches(pharmacy) && departure <= stop.latest;
    });
}

int DeliveryRoute::stopsIn(std::string_view city) const {
    return static_cast<int>(std::count_if(stops_.begin(), stops_.end(), [&](const RouteStop& stop) {
        return stop.destination.city == city;
    }));
}

const std::string& DeliveryRoute::id() const noexcept { return id_; }

void TemperatureSample::validate() const {
    if (minuteOfDay < 0 || minuteOfDay >= 1440 || probeId.empty()) {
        throw DeliveryError("Temperature sample has no valid time or probe ID");
    }
}

bool TemperatureSample::earlierThan(const TemperatureSample& other) const {
    return std::tie(measured, minuteOfDay) < std::tie(other.measured, other.minuteOfDay);
}

TemperatureLog::TemperatureLog(std::string plate) : plate_(std::move(plate)) {
    if (plate_.empty()) {
        throw DeliveryError("Temperature log needs a vehicle plate");
    }
}

void TemperatureLog::append(const TemperatureSample& sample) {
    sample.validate();
    if (!samples_.empty() && !samples_.back().earlierThan(sample)) {
        throw DeliveryError("Temperature samples must be chronological for vehicle " + plate_);
    }
    samples_.push_back(sample);
}

bool TemperatureLog::passed(const TemperatureRange& range, Day departed, Day delivered) const {
    return samples_.size() >= 2 && departed <= delivered && samples_.front().measured == departed
        && samples_.back().measured == delivered && excursions(range) == 0;
}

int TemperatureLog::excursions(const TemperatureRange& range) const {
    return static_cast<int>(std::count_if(samples_.begin(), samples_.end(), [&](const TemperatureSample& reading) {
        return !range.contains(reading.celsius);
    }));
}

Parcel::Parcel(std::string label, std::string seal, const Reservation& reservation, const Catalog& catalog)
    : label_(std::move(label)), seal_(std::move(seal)), contents_(reservation.allocations()),
      acceptedRange_(commonStorage(contents_, catalog)) {
    if (label_.empty() || seal_.empty()) {
        throw DeliveryError("Parcel needs a label and a seal");
    }
}

int Parcel::totalPacks() const {
    int packs = 0;
    for (const Allocation& item : contents_) {
        packs = addPacks(packs, item.packs);
    }
    return packs;
}

int Parcel::packsFrom(std::string_view batchCode, std::string_view sku) const {
    const auto found = std::find_if(contents_.begin(), contents_.end(), [&](const Allocation& item) {
        return item.batchCode == batchCode && item.sku == sku;
    });
    return found == contents_.end() ? 0 : found->packs;
}

bool Parcel::acceptsSeal(std::string_view seal, bool intact) const { return intact && seal == seal_; }
const std::string& Parcel::label() const noexcept { return label_; }
const TemperatureRange& Parcel::acceptedRange() const noexcept { return acceptedRange_; }

void DispatchPlan::verify(const Pharmacy& pharmacy, const Parcel& parcel) const {
    if (shipmentId.empty() || !pharmacy.eligibleOn(departed) || !courier.qualifiesFor(carrier, departed)
        || !vehicle.canCarry(carrier, parcel, departed) || !route.canDepartFor(pharmacy, departed)) {
        throw DeliveryError("Carrier, courier, vehicle or route cannot serve this shipment");
    }
}

bool DeliveryProof::acknowledges(const DispatchPlan& plan, const Pharmacy& pharmacy, const Parcel& parcel) const {
    return shipmentId == plan.shipmentId && pharmacyId == pharmacy.id && !signedBy.empty()
        && received >= plan.departed && received >= plan.route.stopFor(pharmacy).earliest
        && parcel.acceptsSeal(seal, intact);
}

Shipment::Shipment(std::string orderId, Pharmacy pharmacy, Parcel parcel, DispatchPlan plan)
    : orderId_(std::move(orderId)), pharmacy_(std::move(pharmacy)), parcel_(std::move(parcel)),
      plan_(std::move(plan)), log_(plan_.vehicle.plate) {
    if (orderId_.empty()) {
        throw DeliveryError("Shipment needs a sales order");
    }
    plan_.verify(pharmacy_, parcel_);
}

void Shipment::record(const TemperatureSample& sample) {
    if (proof_ || sample.measured < plan_.departed) {
        throw DeliveryError("Temperature observation is outside the trip");
    }
    log_.append(sample);
}

void Shipment::deliver(const DeliveryProof& proof) {
    if (proof_ || !proof.acknowledges(plan_, pharmacy_, parcel_)
        || !log_.passed(parcel_.acceptedRange(), plan_.departed, proof.received)) {
        throw DeliveryError("Delivery proof or temperature record is invalid");
    }
    proof_ = proof;
}

bool Shipment::canReturnOn(Day on, int days) const {
    return proof_ && proof_->received <= on && (on - proof_->received).count() <= days;
}

bool Shipment::late() const {
    return proof_ && !plan_.route.stopFor(pharmacy_).inWindow(proof_->received);
}

int Shipment::temperatureExcursions() const { return log_.excursions(parcel_.acceptedRange()); }
const std::string& Shipment::id() const noexcept { return plan_.shipmentId; }
const std::string& Shipment::orderId() const noexcept { return orderId_; }
const Pharmacy& Shipment::pharmacy() const noexcept { return pharmacy_; }
const Parcel& Shipment::parcel() const noexcept { return parcel_; }
Day Shipment::departed() const noexcept { return plan_.departed; }
bool Shipment::delivered() const noexcept { return proof_.has_value(); }

Money DeliveryQuote::amountFor(const DispatchPlan& plan, const Parcel& parcel) const {
    if (plan.carrier.id != carrierId || plan.route.id() != routeId || plan.departed > validUntil) {
        throw DeliveryError("Delivery offer does not cover this plan");
    }
    return addMoney(flatCharge, packCost(chargePerPack, parcel.totalPacks()));
}

DeliveryPerformance::DeliveryPerformance(Day from, Day until) : from_(from), until_(until) {
    if (from > until) {
        throw ValidationError("Delivery performance period is reversed");
    }
}

void DeliveryPerformance::include(const Shipment& shipment) {
    if (shipment.departed() < from_ || shipment.departed() > until_) {
        return;
    }
    const int excursions = addPacks(excursions_, shipment.temperatureExcursions());
    if (shipment.delivered()) {
        const int delivered = addPacks(delivered_, 1);
        late_ = addPacks(late_, shipment.late() ? 1 : 0);
        delivered_ = delivered;
    }
    excursions_ = excursions;
}

double DeliveryPerformance::onTimePercent() const noexcept {
    return delivered_ == 0 ? 0.0 : 100.0 * (delivered_ - late_) / delivered_;
}

int DeliveryPerformance::excursions() const noexcept { return excursions_; }

} // namespace pharma
