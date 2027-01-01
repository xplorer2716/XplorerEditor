// What the SINGLE and MULTI tabs draw the same way.
// [RQ-GUI-037, RQ-GUI-044, RQ-GUI-062, RQ-MLT-019, ADR-JUC-013, ADR-JUC-018, ADR-JUC-034, ADR-MLT-002 (DEC-MLT-013)]
#include "PanelPainter.hpp"

#include "DesignTokens.hpp"
#include "xplorer/app/ControlTable.hpp"

namespace xplorer::app
{
    namespace
    {
        const juce::Colour& PLATE_TOP = tokens::semantic::panelPlateTop; // brushed-metal gradient stops
        const juce::Colour& PLATE_HI = tokens::semantic::panelPlateHi;
        const juce::Colour& PLATE_MID = tokens::semantic::panelPlateMid;
        const juce::Colour& PLATE_BOT = tokens::semantic::panelPlateBot;
        const juce::Colour& WOOD_0 = tokens::semantic::panelWood0;     // side-rail wood gradient stops
        const juce::Colour& WOOD_1 = tokens::semantic::panelWood1;
        const juce::Colour& WOOD_2 = tokens::semantic::panelWood2;
        const juce::Colour& WOOD_3 = tokens::semantic::panelWood3;
        const juce::Colour& WOOD_4 = tokens::semantic::panelWood4;
        const juce::Colour& WOOD_GRAIN = tokens::semantic::panelWoodGrain;
        constexpr int RAIL_WIDTH = PANEL_RAIL_WIDTH;
        constexpr int SECTION_LABEL_GAP = tokens::component::sectionLabelGap;
        constexpr int SECTION_LEAD_STUB = tokens::component::sectionLeadStub;

        // Cap height of a font, from the OUTLINE bounds of a reference capital.
        // juce::Font exposes no cap-height metric, and a GlyphArrangement's
        // bounding box is no substitute: PositionedGlyph::getBounds() reports
        // the font's full line box (`font.getHeight()`, ascent + descent), which
        // is what first made the section rule visibly taller than the label in
        // front of it. 'H' is flat-topped at the cap height and sits on the
        // baseline, so its outline height IS the cap height. Measuring one fixed
        // reference glyph — rather than each label's own ink — also keeps every
        // section rule the same height, instead of varying with whether a label
        // happens to contain a '/' or a digit.
        // [RQ-GUI-062, RQ-DSN-101, ADR-JUC-034 (DEC-JUC-109)]
        float capHeight(const juce::Font& f)
        {
            juce::GlyphArrangement reference;
            reference.addLineOfText(f, "H", 0.0F, 0.0F);
            juce::Path outline;
            reference.createPath(outline);
            return outline.getBounds().getHeight();
        }

        // One wood side rail: a horizontal gradient, grain hairlines drawn from
        // `rng`, and two dark edge lines. Both rails share one generator and are
        // painted in order, so the second rail's grain continues the first's
        // sequence and every repaint is identical. [RQ-GUI-037, ADR-JUC-013,
        // RQ-QLT-018, TASK-QLT-018]
        void paintWoodRail(juce::Graphics& g, int x, int height, juce::Random& rng)
        {
            const auto uni = [&rng](float a, float b) { return a + (b - a) * rng.nextFloat(); };
            juce::ColourGradient wood{WOOD_0, static_cast<float>(x), 0.0F,
                                      WOOD_4, static_cast<float>(x + RAIL_WIDTH), 0.0F, false};
            wood.addColour(0.25, WOOD_1);
            wood.addColour(0.55, WOOD_2);
            wood.addColour(0.85, WOOD_3);
            g.setGradientFill(wood);
            g.fillRect(x, 0, RAIL_WIDTH, height);

            for (int i = 0; i < 90; ++i) // grain
            {
                const float gx = static_cast<float>(x) + uni(2.0F, 26.0F);
                const float gy = uni(0.0F, static_cast<float>(height));
                const float len = uni(30.0F, 160.0F);
                const float dx = uni(-2.0F, 2.0F);
                juce::Path grain;
                grain.startNewSubPath(gx, gy);
                grain.quadraticTo(gx + dx, gy + len * 0.5F, gx, gy + len);
                g.setColour(WOOD_GRAIN.withAlpha(uni(0.15F, 0.40F)));
                g.strokePath(grain, juce::PathStrokeType{uni(0.5F, 1.6F)});
            }
            g.setColour(juce::Colours::black.withAlpha(0.45F));
            g.fillRect(x, 0, 2, height);
            g.fillRect(x + 26, 0, 2, height);
        }

        // The rule of a section header. Lead-in stub: flat block hue at full
        // opacity, the same colour as the label and as the first pixel of the run
        // after it, so the three read as one interrupted rule. Only the run AFTER
        // the label carries the fade. [RQ-GUI-062, ADR-JUC-034 (DEC-JUC-108),
        // RQ-QLT-018, TASK-QLT-018]
        void fillSectionBar(juce::Graphics& g, int x, float barX, float barEnd, float barY, float barHeight,
                            const juce::Colour& block)
        {
            g.setColour(block);
            g.fillRect(static_cast<float>(x), barY, static_cast<float>(SECTION_LEAD_STUB), barHeight);

            juce::ColourGradient bar{block, barX, barY,
                                     block.withAlpha(tokens::component::sectionBarFadeEnd),
                                     barEnd, barY, false};
            g.setGradientFill(bar);
            g.fillRect(barX, barY, barEnd - barX, barHeight);
        }
    }

    // [RQ-GUI-037]
    juce::Font panelFont(float size, bool bold)
    {
        juce::Font f{juce::FontOptions{size}};
        f.setBold(bold);
        return f;
    }

    // A labelled block is filled with its identity hue at blockFillAlpha and
    // framed with a top-bright/bottom-dark gradient, so it reads as a slightly
    // raised plate; passing no colour keeps the neutral unfilled frame used by
    // control sub-panels. Ported 1:1 from the owner-validated mockup.
    // [RQ-GUI-044, RQ-DSN-094, ADR-JUC-018 (DEC-JUC-025/026), RQ-QLT-018,
    // TASK-QLT-018]
    void paintBlockFrame(juce::Graphics& g, float x, float y, float w, float h, const juce::Colour* block)
    {
        if (block != nullptr)
        {
            g.setColour(block->withAlpha(tokens::component::blockFillAlpha));
            g.fillRoundedRectangle(x, y, w, h, tokens::semantic::radiusControl);
            juce::ColourGradient relief{*block, x, y,
                                        block->darker(tokens::component::blockFrameRelief),
                                        x, y + h, false};
            g.setGradientFill(relief);
        }
        else
        {
            g.setColour(tokens::semantic::diagramFrame);
        }
        g.drawRoundedRectangle(x, y, w, h, tokens::semantic::radiusControl, tokens::semantic::strokeDiagram);
    }

    // [RQ-GUI-037, ADR-JUC-013]
    void paintPanelPlate(juce::Graphics& g)
    {
        const int W = LOGICAL_CANVAS_WIDTH;
        const int H = LOGICAL_CANVAS_HEIGHT;

        // Deterministic textures: a fixed seed makes every repaint identical
        // (ADR-JUC-013 §2), so the brushed/grain hairlines never shimmer.
        juce::Random rng{42};

        // ---- metal plate ---------------------------------------------------
        // Plate + wood rails fill the whole canvas (top and bottom margins
        // included) so the diagram's top/bottom gaps read as continuous panel
        // material rather than a black band cutting against the menu bar; only
        // a gentle vertical luminance gradient, no brushed streaks. [RQ-GUI-037]
        juce::ColourGradient metal{PLATE_TOP, 0.0F, 0.0F, PLATE_BOT, 0.0F, static_cast<float>(H), false};
        metal.addColour(0.25, PLATE_HI);
        metal.addColour(0.60, PLATE_MID);
        g.setGradientFill(metal);
        g.fillRect(0, 0, W, H);

        // ---- wood side rails ------------------------------------------------
        paintWoodRail(g, 0, H, rng);
        paintWoodRail(g, W - RAIL_WIDTH, H, rng);
    }

    // The label is measured, and the rule is as tall as its capitals: see
    // capHeight(). The label comes after a short stub of the rule.
    // [RQ-GUI-062, ADR-JUC-034 (DEC-JUC-107, DEC-JUC-108, DEC-JUC-109)]
    void paintSectionHeader(juce::Graphics& g, juce::Point<int> baselineStart, const juce::String& label,
                            const juce::Colour& block, int width)
    {
        const auto font = panelFont(tokens::semantic::textTitle, true);
        const int x = baselineStart.x;
        const auto labelX = static_cast<float>(x + SECTION_LEAD_STUB + SECTION_LABEL_GAP);
        // GlyphArrangement, not the deprecated Font::getStringWidthFloat.
        const auto barX = labelX + juce::GlyphArrangement::getStringWidth(font, label) + SECTION_LABEL_GAP;
        const auto barHeight = capHeight(font);
        g.setColour(block);
        g.setFont(font);
        g.drawSingleLineText(label, static_cast<int>(labelX), baselineStart.y, juce::Justification::left);
        fillSectionBar(g, x, barX, static_cast<float>(x + width), static_cast<float>(baselineStart.y) - barHeight, barHeight,
                       block);
    }
}
