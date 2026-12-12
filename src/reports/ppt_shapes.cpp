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
std::string ShapeText(int id, int x, int y, int cx, int cy, const std::wstring& text, int size, const char* color, bool bold){
    std::ostringstream ss;
    std::string languageTag = LanguageToString(CurrentTranslationLanguage());
    if (languageTag == "en") languageTag = "en-US";
    ss << "<p:sp><p:nvSpPr><p:cNvPr id=\"" << id << "\" name=\"Text" << id
       << "\"/><p:cNvSpPr txBox=\"1\"/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"" << x << "\" y=\"" << y
       << "\"/><a:ext cx=\"" << cx << "\" cy=\"" << cy << "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"
       << "<a:noFill/><a:ln><a:noFill/></a:ln></p:spPr><p:txBody><a:bodyPr wrap=\"square\"/><a:lstStyle/><a:p>"
       << "<a:r><a:rPr lang=\"" << languageTag << "\" sz=\"" << size << "\"" << (bold ? " b=\"1\"" : "") << "><a:solidFill><a:srgbClr val=\""
       << color << "\"/></a:solidFill></a:rPr><a:t>" << XmlCell(text) << "</a:t></a:r></a:p></p:txBody></p:sp>";
    return ss.str();
}

std::string RectShape(int id, int x, int y, int cx, int cy, const char* fill, const char* line, int alpha){
    std::ostringstream ss;
    ss << "<p:sp><p:nvSpPr><p:cNvPr id=\"" << id << "\" name=\"Rect" << id
       << "\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"" << x << "\" y=\"" << y
       << "\"/><a:ext cx=\"" << cx << "\" cy=\"" << cy << "\"/></a:xfrm><a:prstGeom prst=\"roundRect\"><a:avLst/></a:prstGeom>"
       << "<a:solidFill><a:srgbClr val=\"" << fill << "\"><a:alpha val=\"" << alpha << "\"/></a:srgbClr></a:solidFill>"
       << "<a:ln w=\"12000\"><a:solidFill><a:srgbClr val=\"" << line << "\"/></a:solidFill></a:ln></p:spPr></p:sp>";
    return ss.str();
}

std::string LineShape(int id, int x1, int y1, int x2, int y2, const char* color, int width){
    std::ostringstream ss;
    bool flipH = x2 < x1;
    bool flipV = y2 < y1;
    ss << "<p:cxnSp><p:nvCxnSpPr><p:cNvPr id=\"" << id << "\" name=\"Line" << id
       << "\"/><p:cNvCxnSpPr/><p:nvPr/></p:nvCxnSpPr><p:spPr><a:xfrm";
    if (flipH) ss << " flipH=\"1\"";
    if (flipV) ss << " flipV=\"1\"";
    ss << "><a:off x=\"" << std::min(x1, x2) << "\" y=\"" << std::min(y1, y2)
       << "\"/><a:ext cx=\"" << std::max(1, std::abs(x2 - x1)) << "\" cy=\"" << std::max(1, std::abs(y2 - y1)) << "\"/></a:xfrm>"
       << "<a:prstGeom prst=\"line\"><a:avLst/></a:prstGeom><a:ln w=\"" << width << "\"><a:solidFill><a:srgbClr val=\""
       << color << "\"/></a:solidFill></a:ln></p:spPr></p:cxnSp>";
    return ss.str();
}

std::string TriangleShape(int id, int x1, int y1, int x2, int y2, int x3, int y3, const char* fill){
    std::ostringstream ss;
    ss << "<p:sp><p:nvSpPr><p:cNvPr id=\"" << id << "\" name=\"PieSlice" << id
       << "\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"12192000\" cy=\"6858000\"/></a:xfrm>"
       << "<a:custGeom><a:avLst/><a:gdLst/><a:ahLst/><a:cxnLst/><a:rect l=\"0\" t=\"0\" r=\"12192000\" b=\"6858000\"/>"
       << "<a:pathLst><a:path w=\"12192000\" h=\"6858000\"><a:moveTo><a:pt x=\"" << x1 << "\" y=\"" << y1
       << "\"/></a:moveTo><a:lnTo><a:pt x=\"" << x2 << "\" y=\"" << y2 << "\"/></a:lnTo><a:lnTo><a:pt x=\""
       << x3 << "\" y=\"" << y3 << "\"/></a:lnTo><a:close/></a:path></a:pathLst></a:custGeom>"
       << "<a:solidFill><a:srgbClr val=\"" << fill << "\"/></a:solidFill><a:ln><a:noFill/></a:ln></p:spPr></p:sp>";
    return ss.str();
}

std::string EllipseShape(int id, int x, int y, int cx, int cy, const char* fill, const char* line, int alpha){
    std::ostringstream ss;
    ss << "<p:sp><p:nvSpPr><p:cNvPr id=\"" << id << "\" name=\"Ellipse" << id
       << "\"/><p:cNvSpPr/><p:nvPr/></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"" << x << "\" y=\"" << y
       << "\"/><a:ext cx=\"" << cx << "\" cy=\"" << cy << "\"/></a:xfrm><a:prstGeom prst=\"ellipse\"><a:avLst/></a:prstGeom>"
       << "<a:solidFill><a:srgbClr val=\"" << fill << "\"><a:alpha val=\"" << alpha << "\"/></a:srgbClr></a:solidFill>"
       << "<a:ln w=\"18000\"><a:solidFill><a:srgbClr val=\"" << line << "\"/></a:solidFill></a:ln></p:spPr></p:sp>";
    return ss.str();
}

void AddPieShape(std::ostringstream& ss, int& id, const PptStats& stats, int cx, int cy, int radius){
    int values[] = {stats.present, stats.absent, stats.late, stats.other};
    const char* colors[] = {"8CA39A", "A67575", "A89876", "9A9A9A"};
    if (stats.total <= 0) {
        ss << EllipseShape(id++, cx - radius, cy - radius, radius * 2, radius * 2, "1A1A1A", "E0E0E0", 100000);
        return;
    }

    double angle = -90.0;
    for (int i = 0; i < 4; ++i) {
        if (values[i] <= 0) continue;
        double sweep = values[i] * 360.0 / stats.total;
        int steps = std::max(1, (int)std::ceil(sweep / 8.0));
        for (int step = 0; step < steps; ++step) {
            double a1 = angle + sweep * step / steps - (step > 0 ? 0.55 : 0.0);
            double a2 = angle + sweep * (step + 1) / steps + (step + 1 < steps ? 0.55 : 0.0);
            double r1 = a1 * 3.14159265358979323846 / 180.0;
            double r2 = a2 * 3.14159265358979323846 / 180.0;
            int x2 = cx + (int)std::round(radius * std::cos(r1));
            int y2 = cy + (int)std::round(radius * std::sin(r1));
            int x3 = cx + (int)std::round(radius * std::cos(r2));
            int y3 = cy + (int)std::round(radius * std::sin(r2));
            ss << TriangleShape(id++, cx, cy, x2, y2, x3, y3, colors[i]);
        }
        angle += sweep;
    }
    ss << EllipseShape(id++, cx - radius, cy - radius, radius * 2, radius * 2, "FFFFFF", "E0E0E0", 0);
}


} // namespace attendance
