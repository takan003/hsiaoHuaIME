#include "macros.h"

#include <ctime>
#include <iomanip>
#include <sstream>

namespace HsiaoHua {
namespace {

std::string Pad2(int value) {
  std::ostringstream out;
  out << std::setw(2) << std::setfill('0') << value;
  return out.str();
}

}  // namespace

std::string ExpandMacro(const std::string& name) {
  const std::time_t now = std::time(nullptr);
  std::tm local {};
  localtime_s(&local, &now);
  const int year = local.tm_year + 1900;
  const int month = local.tm_mon + 1;
  const int day = local.tm_mday;
  static const char* kWeekday[] = {"日", "一", "二", "三", "四", "五", "六"};

  if (name == "MACRO@DATE_TODAY_SHORT" || name == "MACRO@DATE_TODAY_MEDIUM") {
    return std::to_string(year) + "/" + Pad2(month) + "/" + Pad2(day);
  }
  if (name == "MACRO@DATE_TODAY_MEDIUM_ROC") {
    return std::to_string(year - 1911) + "/" + Pad2(month) + "/" + Pad2(day);
  }
  if (name == "MACRO@DATE_TODAY_MEDIUM_CHINESE") {
    return std::to_string(year) + "年" + std::to_string(month) + "月" + std::to_string(day) + "日";
  }
  if (name == "MACRO@DATE_TODAY_WEEKDAY" || name == "MACRO@DATE_TODAY_WEEKDAY_SHORT") {
    return std::string("星期") + kWeekday[local.tm_wday];
  }
  if (name == "MACRO@DATE_TOMORROW_SHORT" || name == "MACRO@DATE_TOMORROW_MEDIUM") {
    std::tm next = local;
    next.tm_mday += 1;
    std::mktime(&next);
    return std::to_string(next.tm_year + 1900) + "/" + Pad2(next.tm_mon + 1) + "/" + Pad2(next.tm_mday);
  }
  if (name == "MACRO@TIME_NOW_SHORT" || name == "MACRO@TIME_NOW_MEDIUM") {
    return Pad2(local.tm_hour) + ":" + Pad2(local.tm_min);
  }
  if (name.rfind("MACRO@", 0) == 0) return {};
  return name;
}

}  // namespace HsiaoHua
