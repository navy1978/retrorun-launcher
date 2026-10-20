#pragma once
#include <array>
#include <ctime>
#include <string>
#include <string_view>

enum class DateFormat { YearMonthDay, DayMonthYear, MonthDayYear };
inline constexpr std::array<std::string_view,3> dateFormatNames{{"ymd","dmy","mdy"}};
inline constexpr std::array<const char*,3> dateFormatLabels{{"YYYY-MM-DD","DD/MM/YYYY","MM/DD/YYYY"}};
inline std::string displayDate(const std::tm& local,DateFormat format){
    char out[32]{};
    const auto value=static_cast<unsigned>(format);
    const char* pattern=value==1?"%d/%m/%Y":value==2?"%m/%d/%Y":"%Y-%m-%d";
    return std::strftime(out,sizeof(out),pattern,&local)?out:"";
}
inline std::string displayTime(const std::tm& local,bool clock24Hour){
    char out[32]{};
    if(clock24Hour)return std::strftime(out,sizeof(out),"%H:%M",&local)?out:"";
    // Keep AM/PM available independently of the host's locale catalogs.
    const int hour=local.tm_hour%12?local.tm_hour%12:12;
    const auto hours=std::to_string(hour),minutes=std::to_string(local.tm_min);
    return (hour<10?"0":"")+hours+":"+(local.tm_min<10?"0":"")+minutes+(local.tm_hour<12?" AM":" PM");
}
