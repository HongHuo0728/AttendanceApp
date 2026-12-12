#pragma once

#include "core/types.h"

namespace attendance {

struct RecordChange { size_t row; AttendanceRecord value; };
// Changes must be sorted, unique and in range. The caller retains the original
// sheet until validation and the undo snapshot have both succeeded.
WorkbookValidationIssue ValidateRecordChanges(const std::vector<AttendanceSheet>& sheets,
    const AttendanceSheet* target,const std::vector<RecordChange>& changes);
bool WorkbookFieldIsValid(const std::wstring& value, size_t maximumBytes);
WorkbookValidationIssue ValidateWorkbookModel(const std::vector<AttendanceSheet>& sheets);
std::string SerializeWorkbook();
std::string SerializeWorkbookData(const std::vector<AttendanceSheet>& sheets,int active,int version=6);
bool EncodeWorkbookData(const std::vector<AttendanceSheet>& sheets,int active,std::string& output,int version=6);
bool EncodeV5Compatible(std::string& output);
bool DeserializeWorkbookData(const std::string& plainText, std::vector<AttendanceSheet>& output, int& active);
bool DeserializeWorkbook(const std::string& plainText, std::vector<AttendanceSheet>& output);
std::string Base64Encode(const std::string& input);
bool Base64Decode(std::string_view input, std::string& output);
bool DecodeAttd(const std::string& fileText, std::string& plainText);
bool EncodeCurrentWorkbook(std::string& encoded);

} // namespace attendance
