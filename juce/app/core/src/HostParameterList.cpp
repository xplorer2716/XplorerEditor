// [RQ-VST-004, RQ-VST-005, ADR-VST-001 (DEC-VST-004, DEC-VST-005)]
#include "xplorer/app/HostParameterList.hpp"

#include "xplorer/app/ControlMetadata.hpp"
#include "xplorer/app/PageFamilyModel.hpp"
#include "xplorer/model/XpanderParameter.hpp"
#include "xplorer/model/XpanderTone.hpp"

#include <utility>

namespace xplorer::app
{
    namespace
    {
        /// The texts of the control that shows the parameter, if there is one
        /// for each value. [RQ-VST-004]
        std::vector<std::string> labelsFor(const std::string& parameterName, int minimum, int maximum)
        {
            const auto family = familyParameterFor(parameterName);
            const auto controlId = family.has_value() ? family->controlTag : parameterName;
            auto labels = comboLabelsForControl(controlId);
            for (const auto& [label, value] : radioPanelOptions(controlId))
            {
                labels.push_back(label);
            }
            const auto valueCount = static_cast<std::size_t>(maximum - minimum + 1);
            if (labels.empty() && minimum == 0 && maximum == 1)
            {
                labels = {"OFF", "ON"};
            }
            return minimum == 0 && labels.size() == valueCount ? labels : std::vector<std::string>{};
        }
    }

    // [RQ-VST-004]
    std::vector<HostParameterDescription> hostParameterList()
    {
        const model::XpanderTone tone;
        std::vector<HostParameterDescription> list;
        for (const auto& entry : tone.parameterMap())
        {
            const auto& parameter = *entry.parameter;
            if (dynamic_cast<const model::XpanderModMatrixParameter*>(&parameter) == nullptr)
            {
                HostParameterDescription description{entry.name, parameterDisplayName(entry.name), parameter.minValue(),
                                                     parameter.maxValue(), parameter.value(),
                                                     labelsFor(entry.name, parameter.minValue(), parameter.maxValue()), 0};
                list.push_back(std::move(description));
            }
        }
        for (int line = 1; line <= model::constants::MODENTRIES_COUNT; ++line)
        {
            const auto name = model::XpanderTone::amountSourceParameterNameForEntry(line);
            list.push_back({name, parameterDisplayName(name), model::ModulationMatrixEntry::MIN_AMOUNT,
                            model::ModulationMatrixEntry::MAX_AMOUNT, 0, {}, line});
        }
        return list;
    }
}
