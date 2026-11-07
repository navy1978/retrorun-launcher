#pragma once
#include <string_view>
#include <set>
#include <string>
#include <stdexcept>
namespace free_games {
// Validate the full document before using the existing bounded JSON adapter.
// In particular reject duplicate/escaped property names and trailing garbage.
class StrictCatalogJson {
 std::string_view text;std::size_t at=0;
 [[noreturn]] void bad(){throw std::runtime_error("Malformed Free Games JSON");}
 void space(){while(at<text.size() && (text[at]==' ' || text[at]=='\n' || text[at]=='\t' || text[at]=='\r'))++at;}
 bool take(char c){space();if(at<text.size() && text[at]==c){++at;return true;}return false;}
 unsigned hex(){unsigned n=0;for(int i=0;i<4;++i){if(at==text.size())bad();const char c=text[at++];const int d=c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:c>='A' && c<='F'?c-'A'+10:-1;if(d<0)bad();n=n*16+d;}return n;}
 std::string key(){space();if(!take('"'))bad();const auto start=at;while(at<text.size() && text[at]!='"'){const auto c=text[at++];if(!((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c=='-'))bad();}if(at==text.size())bad();auto result=std::string(text.substr(start,at-start));++at;return result;}
 void string(){if(!take('"'))bad();while(at<text.size()){const auto c=static_cast<unsigned char>(text[at++]);if(c=='"')return;if(c<32)bad();if(c!='\\')continue;if(at==text.size())bad();const auto e=text[at++];if(e=='u'){const auto n=hex();if(n<32 && n!=9 && n!=10 && n!=13)bad();if(n>=0xd800 && n<=0xdbff){if(at+2>text.size() || text.substr(at,2)!="\\u")bad();at+=2;const auto low=hex();if(low<0xdc00 || low>0xdfff)bad();}else if(n>=0xdc00 && n<=0xdfff)bad();else if(n==0xfffe || n==0xffff)bad();}else if(e!='"' && e!='\\' && e!='/' && e!='n' && e!='r' && e!='t')bad();}bad();}
 void number(){const auto start=at;if(text[at]=='-')++at;if(at==text.size())bad();if(text[at]=='0')++at;else{if(text[at]<'1' || text[at]>'9')bad();while(at<text.size() && text[at]>='0' && text[at]<='9')++at;}if(at<text.size() && text[at]=='.'){++at;const auto first=at;while(at<text.size() && text[at]>='0' && text[at]<='9')++at;if(at==first)bad();}if(at<text.size() && (text[at]=='e' || text[at]=='E')){++at;if(at<text.size() && (text[at]=='+' || text[at]=='-'))++at;const auto first=at;while(at<text.size() && text[at]>='0' && text[at]<='9')++at;if(at==first)bad();}if(at==start)bad();}
 void value(unsigned depth){space();if(depth>40 || at==text.size())bad();const char c=text[at];if(c=='{'){++at;std::set<std::string> names;if(take('}'))return;do{if(!names.insert(key()).second || !take(':'))bad();value(depth+1);if(take('}'))return;}while(take(','));bad();}if(c=='['){++at;if(take(']'))return;do{value(depth+1);if(take(']'))return;}while(take(','));bad();}if(c=='"'){string();return;}for(const auto literal:{std::string_view("true"),std::string_view("false"),std::string_view("null")})if(text.substr(at,literal.size())==literal){at+=literal.size();return;}number();}
public:explicit StrictCatalogJson(std::string_view input):text(input){value(0);space();if(at!=text.size())bad();}
};
}
