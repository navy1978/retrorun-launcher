#pragma once
#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>
#include <string>
// Portable editor state only. Validation/application of OS time stays in ClockBackend.
class DateTimePicker {
public:
    bool set(const std::string& local){
        int year,month,day,hour,minute,used=0;
        if(std::sscanf(local.c_str(),"%d-%d-%d %d:%d%n",&year,&month,&day,&hour,&minute,&used)!=5 || used!=int(local.size()) || year<2020 || year>2099 || month<1 || month>12 || day<1 || day>days(year,month) || hour<0 || hour>23 || minute<0 || minute>59)return false;
        fields_={day,month,year,hour,minute};return true;
    }
    void reset(const std::string& local){
        if(set(local))return;
        const auto now=std::time(nullptr);std::tm time{};
#ifdef _WIN32
        localtime_s(&time,&now);
#else
        localtime_r(&now,&time);
#endif
        fields_={time.tm_mday,time.tm_mon+1,std::clamp(time.tm_year+1900,2020,2099),time.tm_hour,time.tm_min};
        fields_[0]=std::min(fields_[0],days(fields_[2],fields_[1]));
    }
    void adjust(unsigned field,int direction){
        if(field>=fields_.size())return;
        const int low=field==2?2020:field<2?1:0;
        const int high=field==0?days(fields_[2],fields_[1]):field==1?12:field==2?2099:field==3?23:59;
        auto& value=fields_[field];value+=direction>0?1:-1;
        if(value>high)value=low;if(value<low)value=high;
        fields_[0]=std::min(fields_[0],days(fields_[2],fields_[1]));
    }
    std::string field(unsigned index)const{char text[8];std::snprintf(text,sizeof(text),index==2?"%04d":"%02d",fields_.at(index));return text;}
    std::string value()const{char text[24];std::snprintf(text,sizeof(text),"%04d-%02d-%02d %02d:%02d",fields_[2],fields_[1],fields_[0],fields_[3],fields_[4]);return text;}
private:
    static int days(int year,int month){constexpr int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};return lengths[month-1]+(month==2 && year%4==0 && (year%100!=0 || year%400==0));}
    std::array<int,5> fields_{1,1,2020,0,0};
};
