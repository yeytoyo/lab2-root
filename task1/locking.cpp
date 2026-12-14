#include "locking.h"

#include <stdexcept>

namespace compositor {

StripedLocker::StripedLocker(std::size_t stripes) : mutexes_(stripes) {
    if (stripes == 0) {
        throw std::invalid_argument("Число блокировок должно быть положительным");
    }
}

}  // namespace compositor
