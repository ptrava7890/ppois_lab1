#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace learn {

class PlatformError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class ValidationError : public PlatformError { using PlatformError::PlatformError; };
class DuplicateError : public PlatformError { using PlatformError::PlatformError; };
class NotFoundError : public PlatformError { using PlatformError::PlatformError; };
class AccessError : public PlatformError { using PlatformError::PlatformError; };
class ScheduleError : public PlatformError { using PlatformError::PlatformError; };
class EnrollmentError : public PlatformError { using PlatformError::PlatformError; };
class CapacityError : public PlatformError { using PlatformError::PlatformError; };
class DeadlineError : public PlatformError { using PlatformError::PlatformError; };
class AttemptError : public PlatformError { using PlatformError::PlatformError; };
class GradingError : public PlatformError { using PlatformError::PlatformError; };
class ProgressError : public PlatformError { using PlatformError::PlatformError; };
class CertificateError : public PlatformError { using PlatformError::PlatformError; };
class DiscussionError : public PlatformError { using PlatformError::PlatformError; };

template <typename Error>
void require(bool condition, const char* message) {
    if (!condition) {
        throw Error(message);
    }
}

} // namespace learn
