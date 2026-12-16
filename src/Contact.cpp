#include "Contact.h"

#include <iomanip>
#include <sstream>

std::string formatBirthDate(const std::optional<std::chrono::year_month_day>& date) {
    if (!date) {
        return {};
    }

    std::ostringstream result;
    result << std::setfill('0')
           << std::setw(2) << static_cast<unsigned>(date->day()) << '.'
           << std::setw(2) << static_cast<unsigned>(date->month()) << '.'
           << std::setw(4) << static_cast<int>(date->year());
    return result.str();
}
