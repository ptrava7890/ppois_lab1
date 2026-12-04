#pragma once

#include <stdexcept>

namespace pharma {

class PharmaError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class ValidationError : public PharmaError { using PharmaError::PharmaError; };
class NotFoundError : public PharmaError { using PharmaError::PharmaError; };
class DuplicateError : public PharmaError { using PharmaError::PharmaError; };
class AuthorizationError : public PharmaError { using PharmaError::PharmaError; };
class PurchaseError : public PharmaError { using PharmaError::PharmaError; };
class QualityError : public PharmaError { using PharmaError::PharmaError; };
class StorageError : public PharmaError { using PharmaError::PharmaError; };
class StockError : public PharmaError { using PharmaError::PharmaError; };
class PrescriptionError : public PharmaError { using PharmaError::PharmaError; };
class OrderStateError : public PharmaError { using PharmaError::PharmaError; };
class PaymentError : public PharmaError { using PharmaError::PharmaError; };
class DeliveryError : public PharmaError { using PharmaError::PharmaError; };
class ReturnError : public PharmaError { using PharmaError::PharmaError; };

} // namespace pharma
