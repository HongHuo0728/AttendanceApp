#pragma once
#include "core/types.h"
namespace attendance {
std::string ShapeText(int id, int x, int y, int cx, int cy, const std::wstring& text, int size, const char* color, bool bold = false);
std::string RectShape(int id, int x, int y, int cx, int cy, const char* fill, const char* line = "FFFFFF", int alpha = 100000);
std::string LineShape(int id, int x1, int y1, int x2, int y2, const char* color, int width = 36000);
std::string TriangleShape(int id, int x1, int y1, int x2, int y2, int x3, int y3, const char* fill);
std::string EllipseShape(int id, int x, int y, int cx, int cy, const char* fill, const char* line = "FFFFFF", int alpha = 100000);
void AddPieShape(std::ostringstream& ss, int& id, const PptStats& stats, int cx, int cy, int radius);
std::string SlideBackground();
std::string SlideXml(const std::string& body);
std::string BuildPptSlide1(const AttendanceSheet& sheet, const PptStats& stats);
std::string BuildPptSlide2(const PptStats& stats);
std::string BuildPptSlide3(const std::vector<AttendanceRecord>& records);
std::string PptContentTypes();
std::string PptDefaultTextStyleXml();
std::string PptPresPropsXml();
std::string PptViewPropsXml();
std::string PptTableStylesXml();
std::string PptThemeXml();
std::string PptSlideLayoutXml();
std::string PptSlideMasterXml();

} // namespace attendance
