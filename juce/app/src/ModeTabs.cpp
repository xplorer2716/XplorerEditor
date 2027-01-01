// [RQ-MLT-001, RQ-MLT-002, RQ-MLT-015, RQ-MLT-019, ADR-MLT-002 (DEC-MLT-011, DEC-MLT-012)]
#include "ModeTabs.hpp"

#include "DesignTokens.hpp"
#include "XplorerLookAndFeel.hpp"
#include "xplorer/app/ControlTable.hpp"

namespace xplorer::app
{
    static_assert(tokens::component::modeTabsHeight == MODE_TABS_HEIGHT,
                  "the height of the window and the design system must agree");

    namespace
    {
        constexpr auto MULTI_IS_UNAVAILABLE = "Multi patches are available for the Xpander only."; // [RQ-MLT-015]
    }

    // Without the keyboard focus, which the shortcuts of the menus need.
    // [RQ-MLT-001]
    ModeTabs::Tab::Tab(const juce::String& name) : juce::Button(name)
    {
        setWantsKeyboardFocus(false);
        setMouseClickGrabsKeyboardFocus(false);
    }

    // Hover and disabled states as the other controls. [RQ-MLT-019, RQ-DSN-031, RQ-DSN-032, ADR-JUC-017]
    void ModeTabs::Tab::paintButton(juce::Graphics& g, bool isHovered, bool)
    {
        const bool isSelected = getToggleState();
        const float alpha = isEnabled() ? 1.0F : tokens::component::disabledAlpha;
        const auto* look = dynamic_cast<XplorerLookAndFeel*>(&getLookAndFeel());
        const auto accent = look != nullptr ? look->ledColour() : tokens::semantic::indicatorSynthIn;

        // The top corners are hidden by the canvas: the tab comes out of it.
        const auto shape = getLocalBounds().toFloat().withTop(-tokens::semantic::radiusControl);
        auto fill = isSelected ? tokens::semantic::panelPlateBot : tokens::semantic::surfaceRecessed;
        if (isHovered && isEnabled() && !isSelected)
        {
            fill = fill.brighter(tokens::semantic::hoverBrighten);
        }
        g.setColour(fill.withMultipliedAlpha(alpha));
        g.fillRoundedRectangle(shape, tokens::semantic::radiusControl);
        if (isSelected)
        {
            g.setColour(accent);
            g.fillRect(getLocalBounds().removeFromBottom(tokens::component::modeTabMarkHeight));
        }
        else
        {
            g.setColour(tokens::semantic::borderDefault.withMultipliedAlpha(alpha));
            g.drawRoundedRectangle(shape.reduced(tokens::semantic::strokeBorder / 2.0F), tokens::semantic::radiusControl,
                                   tokens::semantic::strokeBorder);
        }

        juce::Font font{juce::FontOptions{tokens::semantic::textLabel}};
        font.setBold(isSelected);
        g.setFont(font);
        g.setColour((isSelected ? tokens::semantic::diagramTitle : tokens::semantic::diagramCaption)
                        .withMultipliedAlpha(alpha));
        g.drawText(getName(), getLocalBounds().withTrimmedBottom(tokens::component::modeTabMarkHeight),
                   juce::Justification::centred, false);
    }

    // [RQ-MLT-001]
    ModeTabs::ModeTabs()
    {
        const auto choose = [this](EditorMode mode)
        {
            return [this, mode]
            {
                if (onChosen)
                {
                    onChosen(mode);
                }
            };
        };
        _single.onClick = choose(EditorMode::Single);
        _multi.onClick = choose(EditorMode::Multi);
        addAndMakeVisible(_single);
        addAndMakeVisible(_multi);
        show(EditorMode::Single, false);
    }

    // [RQ-MLT-001, RQ-MLT-002, RQ-MLT-015]
    void ModeTabs::show(EditorMode mode, bool isMultiAvailable)
    {
        _single.setToggleState(mode == EditorMode::Single, juce::dontSendNotification);
        _multi.setToggleState(mode == EditorMode::Multi, juce::dontSendNotification);
        _multi.setEnabled(isMultiAvailable);
        _multi.setTooltip(isMultiAvailable ? "" : MULTI_IS_UNAVAILABLE);
    }

    // [RQ-MLT-001, RQ-MLT-019]
    void ModeTabs::paint(juce::Graphics& g)
    {
        g.fillAll(tokens::semantic::surfaceBase);
    }

    // [RQ-MLT-001]
    void ModeTabs::resized()
    {
        auto area = getLocalBounds().withTrimmedLeft(tokens::component::panelMargin)
                        .withHeight(tokens::component::modeTabHeight);
        _single.setBounds(area.removeFromLeft(tokens::component::modeTabWidth));
        area.removeFromLeft(tokens::component::modeTabGap);
        _multi.setBounds(area.removeFromLeft(tokens::component::modeTabWidth));
    }
}
