#include "reports/ppt_parts.h"
#include "ui/feedback.h"
#include "core/status.h"
#include "reports/powerpoint.h"
#include "model/query.h"
#include "localization/strings.h"
#include "model/workbook.h"
#include "ui/dialogs.h"
#include "ui/file_dialogs.h"
#include "core/encoding.h"
#include "reports/zip.h"
#include "model/state.h"
#include "settings/state.h"
#include "core/constants.h"
#include "reports/jobs.h"
#include "ui/state.h"

namespace attendance {
namespace {
struct PptRenderOptions {StatsRange range=StatsRange::All;ReportTemplate reportTemplate=ReportTemplate::Complete;};
thread_local PptRenderOptions renderOptions;
struct PptRenderScope {
    PptRenderOptions previous=renderOptions;
    PptRenderScope(StatsRange range,ReportTemplate reportTemplate){renderOptions={range,reportTemplate};}
    ~PptRenderScope(){renderOptions=previous;}
};
}


bool ExportPptxFile(const std::wstring& path);

std::string SlideBackground(){
    return "<p:sp><p:nvSpPr><p:cNvPr id=\"2\" name=\"Background\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr>"
           "<p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"12192000\" cy=\"6858000\"/></a:xfrm>"
           "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"000000\"/></a:solidFill><a:ln><a:noFill/></a:ln></p:spPr></p:sp>";
}

std::string SlideXml(const std::string& body){
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
           "<p:sld xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\">"
           "<p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>"
           + body +
           "</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sld>";
}


int PptStatusBarWidth(int count,int maximum){return static_cast<int>(int64_t{std::clamp(count,0,std::max(1,maximum))}*6000000/std::max(1,maximum));}
std::string BuildPptSlide1(const AttendanceSheet& sheet,const PptStats& stats){
 int id=3;std::ostringstream ss;ss<<SlideBackground();
 ss<<ShapeText(id++,760000,450000,10600000,500000,Tr(L"Attendance Summary",L"出勤摘要"),2900,"FFFFFF",true);
 ss<<ShapeText(id++,760000,1100000,10600000,450000,sheet.name+L" | "+StatsRangeName(renderOptions.range)+L" | "+ReportTemplateName(renderOptions.reportTemplate),1400,"BDBDBD");
 ss<<ShapeText(id++,760000,1750000,10600000,700000,Tr(L"Attendance",L"出勤率")+L"  "+AttendanceRateText(stats),3200,"8CA39A",true);
 int values[]={stats.present,stats.absent,stats.late,stats.other,stats.leave,stats.pending};
 for(int i=0;i<6;++i){int x=760000+(i%3)*3580000,y=2800000+(i/3)*1250000;
  ss<<RectShape(id++,x,y,3300000,1000000,"151515","444444");
  ss<<ShapeText(id++,x+220000,y+150000,2800000,300000,StatusDisplayText(StatusKeys[i]),1250,"BDBDBD",true);
  ss<<ShapeText(id++,x+220000,y+460000,2800000,400000,std::to_wstring(values[i]),2500,"FFFFFF",true);
 }
 std::wstring footer;
 if(renderOptions.reportTemplate==ReportTemplate::Teacher||renderOptions.reportTemplate==ReportTemplate::Complete)footer=sheet.teacher+L" | "+sheet.location+L" | "+sheet.notes;
 else if(renderOptions.reportTemplate==ReportTemplate::Parent)footer=Tr(L"Roster students",L"名单学生")+L": "+std::to_wstring(sheet.students.size());
 ss<<ShapeText(id++,760000,5650000,10600000,650000,footer,1100,"BDBDBD");
 return SlideXml(ss.str());
}
std::string BuildPptSlide2(const PptStats& stats){
 int id=3;std::ostringstream ss;ss<<SlideBackground();
 ss<<ShapeText(id++,760000,500000,10600000,500000,Tr(L"Statistics Chart",L"统计图表"),2900,"FFFFFF",true);
 ss<<ShapeText(id++,760000,1150000,10600000,400000,Tr(L"Attendance",L"出勤率")+L": "+AttendanceRateText(stats),1500,"BDBDBD");
 int values[]={stats.present,stats.absent,stats.late,stats.other,stats.leave,stats.pending};
 const char* colors[]={"8CA39A","A67575","A89876","9A9A9A","7E9CBD","85859C"};
 int maximum=std::max(1,*std::max_element(std::begin(values),std::end(values)));
 for(int i=0;i<6;++i){int y=2100000+i*600000;
  ss<<ShapeText(id++,760000,y,2200000,350000,StatusDisplayText(StatusKeys[i]),1300,"FFFFFF");
  ss<<RectShape(id++,3100000,y+80000,6000000,150000,"242424","242424");
  ss<<RectShape(id++,3100000,y+80000,PptStatusBarWidth(values[i],maximum),150000,colors[i],colors[i]);
  ss<<ShapeText(id++,9500000,y,1600000,350000,std::to_wstring(values[i]),1500,"FFFFFF",true);
 }
 return SlideXml(ss.str());
}
std::string BuildPptSlide3(const std::vector<AttendanceRecord>& records){
 int id=3;std::map<std::wstring,PptStats> aggregated;
 for(const auto& r:records)AccumulateStatus(aggregated[r.dateTime.substr(0,10)],r.status);
 std::vector<std::pair<std::wstring,PptStats>> days(aggregated.begin(),aggregated.end());
 if(days.size()>8)days.erase(days.begin(),days.end()-8);
 std::ostringstream ss;ss<<SlideBackground();
 ss<<ShapeText(id++,760000,500000,10600000,500000,Tr(L"Attendance trend",L"出勤趋势"),2900,"FFFFFF",true);
 const char* colors[]={"8CA39A","A67575","A89876","9A9A9A","7E9CBD","85859C"};
 for(int j=0;j<6;++j){int x=760000+j*1770000;ss<<RectShape(id++,x,1300000,120000,120000,colors[j],colors[j]);ss<<ShapeText(id++,x+180000,1230000,1500000,280000,StatusDisplayText(StatusKeys[j]),950,"BDBDBD");}
 if(days.empty()){ss<<ShapeText(id++,760000,2800000,10600000,500000,Tr(L"No data",L"暂无数据"),2300,"FFFFFF");return SlideXml(ss.str());}
 int maxCount=1;for(const auto& day:days){auto s=day.second;maxCount=std::max({maxCount,s.present,s.absent,s.late,s.other,s.leave,s.pending});}
 const int slot=10600000/static_cast<int>(days.size()),base=5400000,height=3000000;
 for(size_t i=0;i<days.size();++i){const auto& s=days[i].second;int counts[]={s.present,s.absent,s.late,s.other,s.leave,s.pending};int x=760000+static_cast<int>(i)*slot;
  int bar=std::max(1,slot/9);
  for(int j=0;j<6;++j){int h=static_cast<int>(int64_t{counts[j]}*height/maxCount);ss<<RectShape(id++,x+j*(bar+bar/5),base-h,bar,h,colors[j],colors[j]);}
  ss<<ShapeText(id++,x,5550000,slot,300000,days[i].first,750,"BDBDBD");
  ss<<ShapeText(id++,x,5900000,slot,300000,AttendanceRateText(s),850,"FFFFFF",true);
 }
 return SlideXml(ss.str());
}

std::vector<ZipEntry> BuildPptxEntries(const AttendanceSheet& sheet){
    PptStats stats;for(const auto& record:sheet.records)AccumulateStatus(stats,record.status);
    std::vector<ZipEntry> entries;
    entries.push_back({"[Content_Types].xml", PptContentTypes()});
    entries.push_back({"_rels/.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"ppt/presentation.xml\"/><Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/><Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/></Relationships>"});
    entries.push_back({"docProps/app.xml", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\" xmlns:vt=\"http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes\"><Application>AttendanceApp</Application><PresentationFormat>Widescreen</PresentationFormat><Slides>3</Slides></Properties>"});
    entries.push_back({"docProps/core.xml", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" xmlns:dcmitype=\"http://purl.org/dc/dcmitype/\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"><dc:title>Attendance Report</dc:title><dc:creator>AttendanceApp</dc:creator></cp:coreProperties>"});
    entries.push_back({"ppt/presentation.xml", std::string("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><p:presentation xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\" saveSubsetFonts=\"1\"><p:sldMasterIdLst><p:sldMasterId id=\"2147483648\" r:id=\"rId4\"/></p:sldMasterIdLst><p:sldIdLst><p:sldId id=\"256\" r:id=\"rId1\"/><p:sldId id=\"257\" r:id=\"rId2\"/><p:sldId id=\"258\" r:id=\"rId3\"/></p:sldIdLst><p:sldSz cx=\"12192000\" cy=\"6858000\"/><p:notesSz cx=\"6858000\" cy=\"9144000\"/>") + PptDefaultTextStyleXml() + "</p:presentation>"});
    entries.push_back({"ppt/_rels/presentation.xml.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"slides/slide1.xml\"/><Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"slides/slide2.xml\"/><Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"slides/slide3.xml\"/><Relationship Id=\"rId4\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster\" Target=\"slideMasters/slideMaster1.xml\"/><Relationship Id=\"rId5\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/presProps\" Target=\"presProps.xml\"/><Relationship Id=\"rId6\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/viewProps\" Target=\"viewProps.xml\"/><Relationship Id=\"rId7\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/tableStyles\" Target=\"tableStyles.xml\"/><Relationship Id=\"rId8\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"theme/theme1.xml\"/></Relationships>"});
    entries.push_back({"ppt/presProps.xml", PptPresPropsXml()});
    entries.push_back({"ppt/viewProps.xml", PptViewPropsXml()});
    entries.push_back({"ppt/tableStyles.xml", PptTableStylesXml()});
    entries.push_back({"ppt/theme/theme1.xml", PptThemeXml()});
    entries.push_back({"ppt/slideMasters/slideMaster1.xml", PptSlideMasterXml()});
    entries.push_back({"ppt/slideMasters/_rels/slideMaster1.xml.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/><Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"../theme/theme1.xml\"/></Relationships>"});
    entries.push_back({"ppt/slideLayouts/slideLayout1.xml", PptSlideLayoutXml()});
    entries.push_back({"ppt/slideLayouts/_rels/slideLayout1.xml.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster\" Target=\"../slideMasters/slideMaster1.xml\"/></Relationships>"});
    entries.push_back({"ppt/slides/slide1.xml", BuildPptSlide1(sheet, stats)});
    entries.push_back({"ppt/slides/slide2.xml", BuildPptSlide2(stats)});
    entries.push_back({"ppt/slides/slide3.xml", BuildPptSlide3(sheet.records)});
    entries.push_back({"ppt/slides/_rels/slide1.xml.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/></Relationships>"});
    entries.push_back({"ppt/slides/_rels/slide2.xml.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/></Relationships>"});
    entries.push_back({"ppt/slides/_rels/slide3.xml.rels", "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/></Relationships>"});
    return entries;
}

bool ExportPptxFile(const std::wstring& path){
    return PreparePptxExport(path)();
}

std::function<bool()> PreparePptxExport(const std::wstring& path) {
    SyncActiveSheet();EnsureSheets();
    auto sheet=Document().sheets[Document().activeSheet];
    auto range=Document().statsRange;auto reportTemplate=Settings().reportTemplate;
    auto language=Settings().language;auto today=TodayDateKey();
    return [path,sheet=std::move(sheet),range,reportTemplate,language,today]() mutable {
        TranslationScope translation(language);PptRenderScope options(range,reportTemplate);
        sheet.records.erase(std::remove_if(sheet.records.begin(),sheet.records.end(),[&](const auto& record){return !RecordMatchesRangeAt(record,range,today);}),sheet.records.end());
        return WriteZipStore(std::filesystem::path(path),BuildPptxEntries(sheet));
    };
}

void ExportPptx(){
    if (Document().Records().empty()) {
        ShowMessage(Tr(L"There are no records to export.", L"\u6ca1\u6709\u53ef\u5bfc\u51fa\u7684\u8bb0\u5f55\u3002"));
        return;
    }
    std::wstring path = SavePptxFileDialog();
    if (path.empty()) return;
    auto operation=BeginOperation(nullptr,L"PowerPoint");
    auto complete = [operation,path](bool exported) {
        FinishOperation(operation,exported?OperationPhase::Success:OperationPhase::Failure,
            exported?Tr(L"Completed successfully.",L"操作已完成。"):Tr(L"Operation failed. Existing files were preserved.",L"操作失败，已保留原文件。"));
    };
    if (!QueuePreparedReport(Ui().hwnd, [path] { return PreparePptxExport(path); }, complete)) complete(false);
}

} // namespace attendance
