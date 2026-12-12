#pragma once
#include "core/status.h"
#include "localization/strings.h"

namespace attendance {

using ReportLabels = std::array<std::wstring, 6>;

inline ReportLabels LocalizedStatusLabels(){
    ReportLabels labels{};
    for(size_t i=0;i<StatusKeys.size();++i) labels[i]=StatusDisplayText(StatusKeys[i]);
    return labels;
}

inline const std::wstring& ReportStatus(const std::wstring& status, const ReportLabels& labels) {
    const auto index=StatusIndex(status);
    return status==StatusKeys[index]?labels[index]:status;
}

} // namespace attendance
