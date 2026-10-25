#include "../../components/system-service/archive/PreviewCache.h"
#include "Application.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
namespace {
std::string archiveSize(std::uint64_t bytes){const char* units[]={"B","KiB","MiB","GiB"};double value=static_cast<double>(bytes);int unit=0;while(value>=1024 && unit<3){value/=1024;++unit;}std::ostringstream out;out<<std::fixed<<std::setprecision(unit?1:0)<<value<<' '<<units[unit];return out.str();}
// Full values remain in the model and open in the shared text reader. Keep
// single-line previews below GPU texture limits, even for hostile metadata.
std::string archivePreview(const std::string& text){
 if(text.size()<=96)return text;std::size_t end=93;
 while(end>0 && (static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;
 return text.substr(0,end)+"...";
}
bool archiveImage(const std::string& filename){auto ext=std::filesystem::path(filename).extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});return ext==".png" || ext==".jpg" || ext==".jpeg" || ext==".bmp";}
constexpr const char* browserTitle="Internet Archive Browser";
}
void Application::openArchive(){internet_archive::clearPreview(getpid());prepareStorageRoots();if(storageRoots_.empty()){notify("Game storage unavailable",true);return;}archiveRoot_=storageRoots_.front().path;archivePage_=ArchivePage::Home;utility_=Utility::Archive;startArchive("archive-status");}
void Application::showArchive(){
 utility_=Utility::Archive;std::vector<std::string> rows,values;int selected=0;std::string title=tr(browserTitle);
 if(archivePage_==ArchivePage::Home){rows={tr("Search"),tr("Download location")};values={archivePreview(archiveQuery_),archivePreview(archiveDirectory_)};}
 else if(archivePage_==ArchivePage::Results){
  title+=" · "+std::string(tr("Page"))+" "+std::to_string(archiveSearchPage_)+" / "+std::to_string(std::max<std::uint64_t>(1,std::min<std::uint64_t>(400,(archiveTotal_+24)/25)))+(archiveTotal_>10000?"+":"");
  rows.push_back(std::string(tr("Search"))+": "+archivePreview(archiveQuery_));values.push_back("");
  for(const auto& item:archiveResults_){std::string line=item.title;for(const auto* value:{&item.creator,&item.date,&item.type})if(!value->empty())line+=" · "+*value;rows.push_back(archivePreview(line));values.push_back(archivePreview(item.id));}
  if(archiveSearchPage_>1){rows.push_back(tr("Previous page"));values.push_back("");}
  if(std::uint64_t(archiveSearchPage_)*25<archiveTotal_ && archiveSearchPage_<400){rows.push_back(tr("Next page"));values.push_back("");}
  if(archiveResults_.empty())rows.push_back(tr("No results"));selected=archiveResultSelection_;
 }else if(archivePage_==ArchivePage::Item){
  rows={std::string(tr("Files"))+" ("+std::to_string(archiveFileTotal_)+")"};values={""};
  for(const auto& entry:archiveMetadata_){rows.push_back(tr(entry.first.c_str()));values.push_back(archivePreview(entry.second));}
 }else if(archivePage_==ArchivePage::Files){
  title=std::string(tr("FILES"))+" · "+std::to_string(archiveFilePage_)+" / "+std::to_string(std::max<std::uint64_t>(1,(archiveFileTotal_+24)/25));
  for(const auto& file:archiveFiles_){rows.push_back(archivePreview(file.name));values.push_back(archivePreview((file.known?archiveSize(file.bytes):tr("Unknown size"))+(file.format.empty()?"":" · "+file.format)));}
  if(archiveFilePage_>1){rows.push_back(tr("Previous page"));values.push_back("");}
  if(std::uint64_t(archiveFilePage_)*25<archiveFileTotal_){rows.push_back(tr("Next page"));values.push_back("");}
  if(rows.empty())rows.push_back(tr("No files available"));selected=archiveFileSelection_;
 }else if(archivePage_==ArchivePage::File){
  rows={tr("Download"),tr("Filename"),tr("Size"),tr("Format"),tr("Download location")};values={"",archiveFile_.name,archiveFile_.known?archiveSize(archiveFile_.bytes):tr("Unknown size"),archiveFile_.format,archiveDirectory_};if(archiveImage(archiveFile_.name)){rows.insert(rows.begin(),tr("View image"));values.insert(values.begin(),"");}
 }else return;
 for(auto& value:values)value=archivePreview(value);
 optionsMenu_.openUtility(title,std::move(rows));optionsMenu_.setUtilityValues(std::move(values),{});optionsMenu_.setUtilitySelection(selected);
}
void Application::startArchive(const std::string& operation){
 if(archivePage_==ArchivePage::Results)archiveResultSelection_=optionsMenu_.utilitySelection();
 if(archivePage_==ArchivePage::Files)archiveFileSelection_=optionsMenu_.utilitySelection();
 serviceJob_.stop();serviceOperation_=operation;archiveReturn_=archivePage_==ArchivePage::Message?ArchivePage::Home:archivePage_;if(operation=="archive-preview")archiveReturn_=ArchivePage::File;archivePage_=ArchivePage::Busy;utility_=Utility::Archive;
 optionsMenu_.openUtility(tr(browserTitle),{tr((operation=="archive-download" || operation=="archive-preview")?"Downloading file...":"Please wait...")},false);
 std::vector<std::string> args{"--operation",operation,"--preferences",(configDirectory_/"launcher.xml").string(),"--root",archiveRoot_.string()};
 if(operation=="archive-search")args.insert(args.end(),{"--query",archiveQuery_,"--page",std::to_string(archiveSearchPage_)});
 else if(operation!="archive-status"){args.insert(args.end(),{"--identifier",archiveIdentifier_,"--page",std::to_string(archiveFilePage_)});if((operation=="archive-download" || operation=="archive-preview") || operation=="archive-local")args.insert(args.end(),{"--filename",archiveFile_.name});}
 archiveProgress_=UINT64_MAX;
 if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},(operation=="archive-download" || operation=="archive-preview")?3660:60,false,(operation=="archive-download" || operation=="archive-preview"))){
  archivePage_=ArchivePage::Message;optionsMenu_.openUtility(tr(browserTitle),{tr(serviceJob_.error().c_str())},false);
 }
}
void Application::handleArchiveReply(pugi::xml_node root){
 if(!serviceJob_.succeeded() || *root.attribute("error").value()){
  archivePage_=ArchivePage::Message;const auto message=*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error().c_str();
  optionsMenu_.openUtility(tr(browserTitle),{tr(message)},false);std::cerr<<"Internet Archive request failed: "<<serviceOperation_<<'\n';return;
 }
 if(serviceOperation_=="archive-local"){
  if(!root.attribute("found").as_bool()){if(settings_.archiveNoticeVersion<1){archivePage_=ArchivePage::Notice;optionsMenu_.openUtilityQuestion(tr("INTERNET ARCHIVE DOWNLOADS"),tr("Internet Archive contains content uploaded by many different sources. Availability of a file does not necessarily mean that it is free of copyright restrictions. You are responsible for ensuring that your download and use of the content complies with applicable laws and licenses."),tr("I Understand"),8);}else startArchive("archive-preview");return;}
 }
 if((serviceOperation_=="archive-local" || serviceOperation_=="archive-preview") && archiveViewImage_){archivePage_=ArchivePage::Image;optionsMenu_.openUtility(archiveFile_.name,{},false);optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilityImage(root.attribute("path").value());return;}
 if(serviceOperation_=="archive-status"){archiveDirectory_=root.attribute("directory").value();archivePage_=ArchivePage::Home;}
 else if(serviceOperation_=="archive-search"){
  archiveResults_.clear();archiveTotal_=root.attribute("total").as_ullong();archiveSearchPage_=root.attribute("page").as_uint(1);archiveLoadedSearchPage_=archiveSearchPage_;archiveLoadedQuery_=archiveQuery_;
  for(auto item:root.children("item")){if(archiveResults_.size()>=25)break;archiveResults_.push_back({item.attribute("identifier").value(),item.attribute("title").value(),item.attribute("creator").value(),item.attribute("date").value(),item.attribute("mediatype").value()});}
  archiveResultSelection_=archiveResults_.empty()?0:1;archivePage_=ArchivePage::Results;
  std::cerr<<"Internet Archive search: page="<<archiveSearchPage_<<" results="<<archiveResults_.size()<<'\n';
 }else if(serviceOperation_=="archive-item"){
  archiveFiles_.clear();archiveFileTotal_=root.attribute("total").as_ullong();archiveFilePage_=root.attribute("page").as_uint(1);archiveLoadedFilePage_=archiveFilePage_;
  for(auto file:root.children("file")){if(archiveFiles_.size()>=25)break;archiveFiles_.push_back({file.attribute("name").value(),file.attribute("format").value(),file.attribute("bytes").as_ullong(),bool(file.attribute("bytes"))});}
  archiveMetadata_.clear();const std::pair<const char*,const char*> fields[]={{"Title","title"},{"Creator","creator"},{"Date","date"},{"Media type","mediatype"},{"Identifier","identifier"},{"Description","description"},{"License","license"},{"Rights","rights"}};
  for(const auto& field:fields)if(*root.attribute(field.second).value())archiveMetadata_.push_back({field.first,root.attribute(field.second).value()});
  archivePage_=archiveWantFiles_?ArchivePage::Files:ArchivePage::Item;archiveFileSelection_=0;
 }else{
  archivePage_=ArchivePage::Message;archiveReturn_=ArchivePage::File;
  optionsMenu_.openUtilityText(tr(browserTitle),std::string(tr("Download completed"))+"\n\n"+root.attribute("path").value());std::cerr<<"Internet Archive download completed\n";return;
 }
 showArchive();
}
void Application::archiveSearch(){textPurpose_=TextPurpose::ArchiveQuery;textEntry_.open(tr("INTERNET ARCHIVE SEARCH"),archiveQuery_,false,1024);}
void Application::showArchiveField(const std::string& label,const std::string& value){
 archiveTextParent_=archivePage_;archiveTextSelection_=optionsMenu_.utilitySelection();archivePage_=ArchivePage::Text;
 optionsMenu_.openUtilityText(tr(label.c_str()),value.empty()?tr("Unavailable"):value);
}
void Application::confirmArchiveDownload(){
 archivePage_=ArchivePage::Confirm;
 optionsMenu_.openUtilityQuestion(tr("DOWNLOAD FILE?"),archiveFile_.name+"\n"+(archiveFile_.known?archiveSize(archiveFile_.bytes):tr("Unknown size"))+"\n"+archiveDirectory_,tr("Download"));
}
bool Application::handleArchiveUtility(OptionsMenu::Request request){
 if(utility_!=Utility::Archive)return false;using Request=OptionsMenu::Request;
 if(request==Request::UtilityBack){
  if(archivePage_==ArchivePage::Image){archivePage_=ArchivePage::Files;showArchive();return true;}
  if(archivePage_==ArchivePage::Text){archivePage_=archiveTextParent_;showArchive();optionsMenu_.setUtilitySelection(archiveTextSelection_);return true;}
  if(archivePage_==ArchivePage::Home){utility_=Utility::None;optionsMenu_.close();return true;}
  if(archivePage_==ArchivePage::Busy){serviceJob_.stop();if(serviceOperation_=="archive-preview")internet_archive::clearPreview(getpid());archivePage_=archiveReturn_==ArchivePage::Confirm?ArchivePage::File:archiveReturn_;}
  else if(archivePage_==ArchivePage::Results)archivePage_=ArchivePage::Home;
  else if(archivePage_==ArchivePage::Item)archivePage_=ArchivePage::Results;
  else if(archivePage_==ArchivePage::Files)archivePage_=ArchivePage::Item;
  else if(archivePage_==ArchivePage::File)archivePage_=ArchivePage::Files;
  else if(archivePage_==ArchivePage::Notice || archivePage_==ArchivePage::Confirm)archivePage_=ArchivePage::File;
  else archivePage_=archiveReturn_==ArchivePage::Confirm?ArchivePage::File:archiveReturn_;
  if(archivePage_==ArchivePage::Results && serviceOperation_=="archive-search"){
   if(archiveLoadedQuery_==archiveQuery_)archiveSearchPage_=archiveLoadedSearchPage_;else archivePage_=ArchivePage::Home;
  }
  if(archivePage_==ArchivePage::Files && serviceOperation_=="archive-item")archiveFilePage_=archiveLoadedFilePage_;
  showArchive();return true;
 }
 if(request==Request::ConfirmUtility){
  if(archivePage_==ArchivePage::Notice){
   try{auto candidate=settings_;candidate.archiveNoticeVersion=1;candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);if(archiveViewImage_)startArchive("archive-preview");else confirmArchiveDownload();}
   catch(...){notify("Cannot save Internet Archive preferences",true);archivePage_=ArchivePage::File;showArchive();}return true;
  }
  if(archivePage_==ArchivePage::Confirm){startArchive("archive-download");std::cerr<<"Internet Archive download started\n";}return true;
 }
 if(request!=Request::UtilitySelect || serviceJob_.running())return true;
 const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
 if(archivePage_==ArchivePage::Home){if(selected==0)archiveSearch();else showArchiveField("Download location",archiveDirectory_);}
 else if(archivePage_==ArchivePage::Results){
  archiveResultSelection_=static_cast<int>(selected);
  if(selected==0)archiveSearch();
  else if(selected<=archiveResults_.size()){archiveIdentifier_=archiveResults_[selected-1].id;archiveWantFiles_=false;archiveFilePage_=1;startArchive("archive-item");}
  else if(selected==archiveResults_.size()+1 && archiveSearchPage_>1){--archiveSearchPage_;startArchive("archive-search");}
  else if(std::uint64_t(archiveSearchPage_)*25<archiveTotal_ && archiveSearchPage_<400){++archiveSearchPage_;startArchive("archive-search");}
 }else if(archivePage_==ArchivePage::Item){if(selected==0){archivePage_=ArchivePage::Files;showArchive();}else if(selected<=archiveMetadata_.size())showArchiveField(archiveMetadata_[selected-1].first,archiveMetadata_[selected-1].second);}
 else if(archivePage_==ArchivePage::Files){
  archiveFileSelection_=static_cast<int>(selected);
  if(selected<archiveFiles_.size()){archiveFile_=archiveFiles_[selected];archiveViewImage_=false;archivePage_=ArchivePage::File;showArchive();}
  else if(selected==archiveFiles_.size() && archiveFilePage_>1){--archiveFilePage_;archiveWantFiles_=true;startArchive("archive-item");}
  else if(std::uint64_t(archiveFilePage_)*25<archiveFileTotal_){++archiveFilePage_;archiveWantFiles_=true;startArchive("archive-item");}
 }else if(archivePage_==ArchivePage::File){
  const bool image=archiveImage(archiveFile_.name);const auto download=image?1u:0u;
  if(image && selected==0){archiveViewImage_=true;startArchive("archive-local");return true;}
  if(selected==download){archiveViewImage_=false;
   if(settings_.archiveNoticeVersion<1){archivePage_=ArchivePage::Notice;optionsMenu_.openUtilityQuestion(tr("INTERNET ARCHIVE DOWNLOADS"),tr("Internet Archive contains content uploaded by many different sources. Availability of a file does not necessarily mean that it is free of copyright restrictions. You are responsible for ensuring that your download and use of the content complies with applicable laws and licenses."),tr("I Understand"),8);}else confirmArchiveDownload();
  }else if(selected>download && selected<download+5){
   const auto field=selected-download;const char* names[]={"","Filename","Size","Format","Download location"};const std::string values[]={"",archiveFile_.name,archiveFile_.known?archiveSize(archiveFile_.bytes):tr("Unknown size"),archiveFile_.format,archiveDirectory_};showArchiveField(names[field],values[field]);
  }
 }

 return true;
}
bool Application::handleArchiveKey(SDL_Keycode key){
 if(utility_!=Utility::Archive)return false;
 if(archivePage_==ArchivePage::Image || archivePage_==ArchivePage::Text || archivePage_==ArchivePage::Busy || archivePage_==ArchivePage::Notice || archivePage_==ArchivePage::Confirm)return false;
 if(key==SDLK_f){archiveSearch();return true;}
 if(key!=SDLK_PAGEUP && key!=SDLK_PAGEDOWN)return false;
 const int direction=key==SDLK_PAGEUP?-1:1;
 if(archivePage_==ArchivePage::Results){const auto next=std::clamp(int(archiveSearchPage_)+direction,1,int(std::max<std::uint64_t>(1,std::min<std::uint64_t>(400,(archiveTotal_+24)/25))));if(next!=int(archiveSearchPage_)){archiveSearchPage_=next;startArchive("archive-search");}return true;}
 if(archivePage_==ArchivePage::Files){const auto next=std::clamp(int(archiveFilePage_)+direction,1,int(std::max<std::uint64_t>(1,(archiveFileTotal_+24)/25)));if(next!=int(archiveFilePage_)){archiveFilePage_=next;archiveWantFiles_=true;startArchive("archive-item");}return true;}return false;
}
void Application::updateArchiveProgress(){
 if(utility_!=Utility::Archive || archivePage_!=ArchivePage::Busy || (serviceOperation_!="archive-download" && serviceOperation_!="archive-preview") || !serviceJob_.running())return;
 idle_.reset(SDL_GetTicks());const auto bytes=serviceJob_.transferred(),total=serviceJob_.transferTotal();if(bytes==archiveProgress_)return;archiveProgress_=bytes;
 std::string progress=archiveSize(bytes);if(total)progress+=" / "+archiveSize(total)+" · "+std::to_string(bytes*100/total)+"%";
 optionsMenu_.openUtility(tr("DOWNLOADING FILE"),{archivePreview(archiveFile_.name),progress,tr("B: Cancel")},false);redraw_=true;
}
