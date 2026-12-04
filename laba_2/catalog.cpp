#include "catalog.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace pharma {

Day day(int year, unsigned month, unsigned date) {
    using namespace std::chrono;
    if (year < 1 || year > 9999) {
        throw ValidationError("Calendar year is outside the supported range");
    }
    const year_month_day value{std::chrono::year{year}, std::chrono::month{month},
                               std::chrono::day{date}};
    if (month > 12 || date > 31 || !value.ok()) {
        throw ValidationError("Invalid calendar date");
    }
    return sys_days{value};
}

Money addMoney(Money left, Money right) {
    if (left < 0 || right < 0 || left > std::numeric_limits<Money>::max() - right) {
        throw ValidationError("Money total is outside the supported range");
    }
    return left + right;
}

Money packCost(Money unitPrice, int packs) {
    if (unitPrice < 0 || packs <= 0 || unitPrice > std::numeric_limits<Money>::max() / packs) {
        throw ValidationError("Invalid price or pack count");
    }
    return unitPrice * packs;
}

int addPacks(int left, int right) {
    if (left < 0 || right < 0 || left > std::numeric_limits<int>::max() - right) {
        throw ValidationError("Pack count is outside the supported range");
    }
    return left + right;
}

bool Address::deliverable() const {
    return !city.empty() && !street.empty() && !building.empty() && !postalCode.empty()
        && std::all_of(postalCode.begin(), postalCode.end(), [](char ch) {
            return ch >= '0' && ch <= '9';
        });
}

bool Address::sameLocation(const Address& other) const {
    return city == other.city && street == other.street && building == other.building
        && postalCode == other.postalCode;
}

bool Contact::canEmail() const {
    const auto at = email.find('@');
    if (at == std::string::npos || at == 0 || email.find('@', at + 1) != std::string::npos
        || email.find_first_of(" \t\r\n") != std::string::npos) {
        return false;
    }
    const auto dot = email.find('.', at + 1);
    return dot != std::string::npos && dot > at + 1 && dot + 1 < email.size();
}

bool Contact::canCall() const {
    std::size_t digits = 0;
    for (std::size_t index = 0; index < phone.size(); ++index) {
        const char ch = phone[index];
        if (ch >= '0' && ch <= '9') {
            ++digits;
        } else if (ch != ' ' && ch != '-' && ch != '(' && ch != ')' && (ch != '+' || index != 0)) {
            return false;
        }
    }
    return digits >= 7 && digits <= 15;
}

bool Contact::reachable() const {
    return !name.empty() && (canEmail() || canCall());
}

TemperatureRange::TemperatureRange(int minimum, int maximum) : minimum_(minimum), maximum_(maximum) {
    if (minimum > maximum) {
        throw ValidationError("Temperature interval is reversed");
    }
}

bool TemperatureRange::contains(int temperature) const noexcept {
    return minimum_ <= temperature && temperature <= maximum_;
}

bool TemperatureRange::covers(const TemperatureRange& range) const noexcept {
    return contains(range.minimum_) && contains(range.maximum_);
}

std::optional<TemperatureRange> TemperatureRange::intersection(const TemperatureRange& range) const {
    const int lower = std::max(minimum_, range.minimum_);
    const int upper = std::min(maximum_, range.maximum_);
    if (lower > upper) {
        return std::nullopt;
    }
    return TemperatureRange(lower, upper);
}

bool Manufacturer::approvedOn(Day on) const {
    return !id.empty() && !name.empty() && !country.empty() && approvedFrom <= on && on <= approvedUntil;
}

void Medicine::validate() const {
    if (sku.empty() || name.empty() || manufacturer.id.empty() || unitsPerPack <= 0 || minimumShelfDays < 0) {
        throw ValidationError("Invalid medicine data");
    }
}

bool Medicine::sellableOn(Day expires, Day on) const {
    return on <= expires && (expires - on).count() >= minimumShelfDays;
}

bool Medicine::acceptsStorage(const TemperatureRange& range) const {
    return storage.covers(range);
}

int Medicine::unitsIn(int packs) const {
    const Money units = packCost(unitsPerPack, packs);
    if (units > std::numeric_limits<int>::max()) {
        throw ValidationError("Too many units in the requested packs");
    }
    return static_cast<int>(units);
}

bool Authorization::permits(const Medicine& medicine, Day on) const {
    return !number.empty() && sku == medicine.sku && validFrom <= on && on <= validUntil
        && medicine.manufacturer.approvedOn(on);
}

bool Authorization::expiresWithin(Day on, int days) const {
    return validFrom <= on && on <= validUntil && (validUntil - on).count() <= days;
}

void Catalog::add(const Medicine& medicine) {
    medicine.validate();
    if (std::any_of(medicines_.begin(), medicines_.end(), [&](const Medicine& entry) {
            return entry.sku == medicine.sku;
        })) {
        throw DuplicateError("Medicine SKU already exists");
    }
    medicines_.push_back(medicine);
}

void Catalog::authorize(const Authorization& authorization) {
    find(authorization.sku);
    if (authorization.number.empty() || authorization.validFrom > authorization.validUntil) {
        throw AuthorizationError("Invalid marketing authorization");
    }
    if (std::any_of(authorizations_.begin(), authorizations_.end(), [&](const Authorization& entry) {
            return entry.number == authorization.number;
        })) {
        throw DuplicateError("Authorization number already exists");
    }
    authorizations_.push_back(authorization);
}

const Medicine& Catalog::find(std::string_view sku) const {
    const auto found = std::find_if(medicines_.begin(), medicines_.end(), [&](const Medicine& entry) {
        return entry.sku == sku;
    });
    if (found == medicines_.end()) {
        throw NotFoundError("Medicine not found: " + std::string(sku));
    }
    return *found;
}

const Medicine& Catalog::saleable(std::string_view sku, Day on) const {
    const Medicine& medicine = find(sku);
    if (std::none_of(authorizations_.begin(), authorizations_.end(), [&](const Authorization& entry) {
            return entry.permits(medicine, on);
        })) {
        throw AuthorizationError("No valid authorization for " + medicine.sku);
    }
    return medicine;
}

std::vector<std::string> Catalog::expiringAuthorizations(Day on, int days) const {
    if (days < 0) {
        throw ValidationError("Authorization review interval cannot be negative");
    }
    std::vector<std::string> result;
    for (const Authorization& entry : authorizations_) {
        if (entry.expiresWithin(on, days)) {
            result.push_back(entry.number);
        }
    }
    return result;
}

bool Supplier::eligibleOn(Day on) const {
    return !id.empty() && !name.empty() && address.deliverable() && contact.reachable() && on <= licenseUntil;
}

bool Supplier::canSupply(const Medicine& medicine, Day on) const {
    return eligibleOn(on) && medicine.acceptsStorage(transport);
}

bool Pharmacy::eligibleOn(Day on) const {
    return !id.empty() && !name.empty() && address.deliverable() && contact.reachable() && on <= licenseUntil;
}

bool Pharmacy::canBuy(const Medicine& medicine, Day on) const {
    return eligibleOn(on) && (!medicine.prescriptionOnly || handlesPrescriptions);
}

bool SupplyAgreement::permits(const Supplier& supplier, const Medicine& medicine, int packs, Day on) const {
    return supplierId == supplier.id && starts <= on && on <= ends && leadDays >= 0
        && minimumPacks > 0 && packs >= minimumPacks && supplier.canSupply(medicine, on);
}

Day SupplyAgreement::deliveryDeadline(Day ordered) const {
    if (leadDays < 0 || ordered < starts || ordered > ends) {
        throw PurchaseError("Purchase date or supplier lead time is invalid");
    }
    return ordered + std::chrono::days{leadDays};
}

bool SupplyAgreement::onTime(Day ordered, Day received) const {
    return ordered <= received && received <= deliveryDeadline(ordered);
}

bool CustomerAgreement::activeFor(const Pharmacy& pharmacy, Day on) const {
    return pharmacyId == pharmacy.id && starts <= on && on <= ends && pharmacy.eligibleOn(on);
}

Day CustomerAgreement::dueOn(Day invoiceDay) const {
    if (termDays < 0 || invoiceDay < starts || invoiceDay > ends) {
        throw PaymentError("Invalid invoice date or payment term");
    }
    return invoiceDay + std::chrono::days{termDays};
}

Money CustomerAgreement::discounted(Money price) const {
    if (price < 0 || discountBasisPoints < 0 || discountBasisPoints > 10000) {
        throw ValidationError("Invalid price or discount rate");
    }
    const Money rebate = (price / 10000) * discountBasisPoints
        + (price % 10000) * discountBasisPoints / 10000;
    return price - rebate;
}

bool CustomerAgreement::permitsCredit(Money outstanding, Money orderTotal) const {
    return outstanding >= 0 && orderTotal >= 0 && creditLimit >= outstanding
        && orderTotal <= creditLimit - outstanding;
}

Prescription::Prescription(std::string number, std::string pharmacyId, std::string sku,
                           Day starts, Day ends, int packs)
    : number_(std::move(number)), pharmacyId_(std::move(pharmacyId)), sku_(std::move(sku)),
      starts_(starts), ends_(ends), remainingPacks_(packs) {
    if (number_.empty() || pharmacyId_.empty() || sku_.empty() || starts > ends || packs <= 0) {
        throw PrescriptionError("Invalid prescription data");
    }
}

const std::string& Prescription::number() const noexcept { return number_; }
int Prescription::remainingPacks() const noexcept { return remainingPacks_; }

bool Prescription::permits(const Pharmacy& pharmacy, const Medicine& medicine, int packs, Day on) const {
    return pharmacy.id == pharmacyId_ && medicine.sku == sku_ && medicine.prescriptionOnly
        && pharmacy.canBuy(medicine, on) && starts_ <= on && on <= ends_
        && packs > 0 && packs <= remainingPacks_;
}

void Prescription::consume(const Pharmacy& pharmacy, const Medicine& medicine, int packs, Day on) {
    if (!permits(pharmacy, medicine, packs, on)) {
        throw PrescriptionError("Prescription does not cover this sale");
    }
    remainingPacks_ -= packs;
}

void PriceTier::validate() const {
    if (sku.empty() || starts > ends || minimumPacks <= 0 || unitPrice <= 0) {
        throw ValidationError("Invalid price tier");
    }
}

bool PriceTier::applies(const Medicine& medicine, int packs, Day on) const {
    return sku == medicine.sku && packs >= minimumPacks && starts <= on && on <= ends;
}

bool PriceTier::conflicts(const PriceTier& other) const {
    return sku == other.sku && minimumPacks == other.minimumPacks
        && starts <= other.ends && other.starts <= ends;
}

void PriceList::add(const PriceTier& tier) {
    tier.validate();
    if (std::any_of(tiers_.begin(), tiers_.end(), [&](const PriceTier& other) {
            return tier.conflicts(other);
        })) {
        throw DuplicateError("Overlapping prices for the same SKU and pack quantity");
    }
    tiers_.push_back(tier);
}

Money PriceList::quote(const Medicine& medicine, int packs, Day on, const CustomerAgreement& agreement) const {
    const PriceTier* best = nullptr;
    for (const PriceTier& tier : tiers_) {
        if (tier.applies(medicine, packs, on) && (best == nullptr || tier.minimumPacks > best->minimumPacks)) {
            best = &tier;
        }
    }
    if (best == nullptr) {
        throw NotFoundError("No price for " + medicine.sku + " and the requested quantity");
    }
    return agreement.discounted(best->unitPrice);
}

std::vector<PriceTier> PriceList::activeFor(const Medicine& medicine, Day on) const {
    std::vector<PriceTier> result;
    for (const PriceTier& tier : tiers_) {
        if (tier.applies(medicine, tier.minimumPacks, on)) {
            result.push_back(tier);
        }
    }
    std::sort(result.begin(), result.end(), [](const PriceTier& a, const PriceTier& b) {
        return a.minimumPacks < b.minimumPacks;
    });
    return result;
}

} // namespace pharma
