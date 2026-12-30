#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include <cstdint>

enum class StudioThemeId
{
    DarkMatte = 0, // Anthracite matte studio chassis
    LightLab  = 1  // Braun / TE anodized light aluminum chassis
};

struct StudioPalette
{
    StudioThemeId id = StudioThemeId::DarkMatte;
    juce::Colour canvas;       // Outermost recessed frame
    juce::Colour chassis;      // Raised main body
    juce::Colour plate;        // Raised module plate / keycap
    juce::Colour plateHover;   // Subtle hover plate
    juce::Colour plateDown;    // Pressed plate
    juce::Colour well;         // Deep recessed OLED/glass display bay
    juce::Colour wellAlt;      // Slightly lifted well strip
    juce::Colour bevelDark;    // Inner top dark bevel
    juce::Colour bevelLight;   // Inner bottom light lip / top chassis highlight
    juce::Colour border;       // Standard 1px hairline
    juce::Colour borderStrong; // Emphasized frame rule
    juce::Colour textPrimary;  // Crisp primary ink
    juce::Colour textSecondary;// Mid-tone silkscreen ink
    juce::Colour textMuted;    // Secondary labels & ticks
    juce::Colour shadowDense;  // Short directional hardware shadow
    juce::Colour ok;           // Signal nominal green
    juce::Colour warn;         // Headroom amber
    juce::Colour clip;         // Peak clip red
    juce::Colour ledOff;       // Unlit LED segment
    juce::Colour grainDark;    // Dark noise grain tint
    juce::Colour grainLight;   // Light noise grain tint
};

namespace StudioTheme
{
    inline StudioPalette getPalette(StudioThemeId id) noexcept
    {
        if (id == StudioThemeId::LightLab)
        {
            StudioPalette p;
            p.id            = StudioThemeId::LightLab;
            p.canvas        = juce::Colour(0xffcfd3d8);
            p.chassis       = juce::Colour(0xffe5e7ea);
            p.plate         = juce::Colour(0xffd9dce1);
            p.plateHover    = juce::Colour(0xffeceef1);
            p.plateDown     = juce::Colour(0xffc9cdd3);
            p.well          = juce::Colour(0xff171b21); // Dark OLED screen recessed in light aluminum (classic TE/Elektron contrast)
            p.wellAlt       = juce::Colour(0xfff1f2f4); // Light recessed input well
            p.bevelDark     = juce::Colour(0x4512161c);
            p.bevelLight    = juce::Colour(0xb0f8f9fb);
            p.border        = juce::Colour(0xffb4bac3);
            p.borderStrong  = juce::Colour(0xff8e96a2);
            p.textPrimary   = juce::Colour(0xff1b2028);
            p.textSecondary = juce::Colour(0xff3e4652);
            p.textMuted     = juce::Colour(0xff5f6876);
            p.shadowDense   = juce::Colour(0x32141820);
            p.ok            = juce::Colour(0xff1e8e62);
            p.warn          = juce::Colour(0xffc97a16);
            p.clip          = juce::Colour(0xffcf3129);
            p.ledOff        = juce::Colour(0xff252a32);
            p.grainDark     = juce::Colour(0x0b151820);
            p.grainLight    = juce::Colour(0x0dfafbfc);
            return p;
        }

        StudioPalette p;
        p.id            = StudioThemeId::DarkMatte;
        p.canvas        = juce::Colour(0xff0d1014);
        p.chassis       = juce::Colour(0xff151920);
        p.plate         = juce::Colour(0xff1d222b);
        p.plateHover    = juce::Colour(0xff252b36);
        p.plateDown     = juce::Colour(0xff12151b);
        p.well          = juce::Colour(0xff0b0e12);
        p.wellAlt       = juce::Colour(0xff0f1217);
        p.bevelDark     = juce::Colour(0xa806080b);
        p.bevelLight    = juce::Colour(0x1fdde8f5);
        p.border        = juce::Colour(0xff28303c);
        p.borderStrong  = juce::Colour(0xff3a4454);
        p.textPrimary   = juce::Colour(0xffdfe5ee);
        p.textSecondary = juce::Colour(0xffaeb7c5);
        p.textMuted     = juce::Colour(0xff778395);
        p.shadowDense   = juce::Colour(0x9006080b);
        p.ok            = juce::Colour(0xff4ac48c);
        p.warn          = juce::Colour(0xffe0a13e);
        p.clip          = juce::Colour(0xffe04e46);
        p.ledOff        = juce::Colour(0xff1c2129);
        p.grainDark     = juce::Colour(0x0b040507);
        p.grainLight    = juce::Colour(0x08e4edf8);
        return p;
    }

    inline juce::Typeface::Ptr monoRegularTypeface()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor(
            BinaryData::JetBrainsMonoRegular_ttf, BinaryData::JetBrainsMonoRegular_ttfSize);
        return tf;
    }

    inline juce::Typeface::Ptr monoMediumTypeface()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor(
            BinaryData::JetBrainsMonoMedium_ttf, BinaryData::JetBrainsMonoMedium_ttfSize);
        return tf;
    }

    inline juce::Typeface::Ptr monoBoldTypeface()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor(
            BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize);
        return tf;
    }

    inline juce::Typeface::Ptr sansRegularTypeface()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor(
            BinaryData::LiberationSansRegular_ttf, BinaryData::LiberationSansRegular_ttfSize);
        return tf;
    }

    inline juce::Typeface::Ptr sansBoldTypeface()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor(
            BinaryData::LiberationSansBold_ttf, BinaryData::LiberationSansBold_ttfSize);
        return tf;
    }

    inline juce::Typeface::Ptr displayCondensedTypeface()
    {
        static juce::Typeface::Ptr tf = juce::Typeface::createSystemTypefaceFor(
            BinaryData::LiberationSansNarrowBold_ttf, BinaryData::LiberationSansNarrowBold_ttfSize);
        return tf;
    }

    inline juce::Font makeMono(float height, bool bold = false, bool medium = false)
    {
        const auto tf = bold ? monoBoldTypeface() : (medium ? monoMediumTypeface() : monoRegularTypeface());
        if (tf != nullptr)
            return juce::Font(juce::FontOptions(tf).withHeight(height));
        return juce::Font(juce::FontOptions(height).withName(juce::Font::getDefaultMonospacedFontName()));
    }

    inline juce::Font makeSans(float height, bool bold = false)
    {
        const auto tf = bold ? sansBoldTypeface() : sansRegularTypeface();
        if (tf != nullptr)
            return juce::Font(juce::FontOptions(tf).withHeight(height));
        return juce::Font(juce::FontOptions(height));
    }

    inline juce::Font makeDisplay(float height)
    {
        const auto tf = displayCondensedTypeface();
        if (tf != nullptr)
            return juce::Font(juce::FontOptions(tf).withHeight(height));
        return juce::Font(juce::FontOptions(height).withStyle("Bold"));
    }

    inline const juce::Image& getGrainTile(StudioThemeId id)
    {
        auto buildTile = [](StudioThemeId tid) -> juce::Image
        {
            constexpr int kSize = 128;
            juce::Image img(juce::Image::ARGB, kSize, kSize, true);
            const auto pal = getPalette(tid);
            uint32_t seed = (tid == StudioThemeId::LightLab) ? 0x6a93c117u : 0x91e10da5u;
            for (int y = 0; y < kSize; ++y)
            {
                for (int x = 0; x < kSize; ++x)
                {
                    seed ^= seed << 13;
                    seed ^= seed >> 17;
                    seed ^= seed << 5;
                    const uint32_t v = seed & 0xffu;
                    if (v < 96u)
                        img.setPixelAt(x, y, pal.grainDark);
                    else if (v > 180u)
                        img.setPixelAt(x, y, pal.grainLight);
                }
            }
            return img;
        };

        static juce::Image darkTile = buildTile(StudioThemeId::DarkMatte);
        static juce::Image lightTile = buildTile(StudioThemeId::LightLab);
        return (id == StudioThemeId::LightLab) ? lightTile : darkTile;
    }

    // Draw subtle procedural anodized/powdercoat grain over a rectangular region
    inline void paintSurfaceGrain(juce::Graphics& g, juce::Rectangle<int> area, StudioThemeId id)
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(area);
        const auto& tile = getGrainTile(id);
        g.setTiledImageFill(tile, 0, 0, 1.0f);
        g.fillRect(area);
    }

    // Draw a crisp 3-plane recessed OLED/glass display bezel (dark inner top bevel + light bottom lip)
    inline void paintRecessedBay(juce::Graphics& g, juce::Rectangle<float> r, const StudioPalette& p,
                                 juce::Colour fillColour, float radius = 1.0f)
    {
        g.setColour(fillColour);
        g.fillRoundedRectangle(r, radius);

        // Dark top/left inner shadow bevel
        g.setColour(p.bevelDark);
        g.drawHorizontalLine(static_cast<int>(r.getY() + 1.0f), r.getX() + 1.0f, r.getRight() - 1.0f);
        g.drawVerticalLine(static_cast<int>(r.getX() + 1.0f), r.getY() + 1.0f, r.getBottom() - 1.0f);

        // Outer hairline border
        g.setColour(p.border);
        g.drawRoundedRectangle(r.reduced(0.5f), radius, 1.0f);

        // Crisp bottom light lip outside recessed cavity
        g.setColour(p.bevelLight);
        g.drawHorizontalLine(static_cast<int>(r.getBottom() + 0.5f), r.getX() + 1.0f, r.getRight() - 1.0f);
    }

    // Draw silkscreened module plate with subtle 1px frame and engineering alignment ticks
    inline void paintModulePlate(juce::Graphics& g, juce::Rectangle<float> r, const StudioPalette& p,
                                 bool showAlignmentTicks = false)
    {
        g.setColour(p.chassis.interpolatedWith(p.plate, 0.25f));
        g.fillRoundedRectangle(r, 2.0f);

        g.setColour(p.border);
        g.drawRoundedRectangle(r.reduced(0.5f), 2.0f, 1.0f);

        g.setColour(p.bevelLight.withMultipliedAlpha(0.65f));
        g.drawHorizontalLine(static_cast<int>(r.getY() + 1.0f), r.getX() + 2.0f, r.getRight() - 2.0f);

        if (showAlignmentTicks)
        {
            g.setColour(p.borderStrong);
            constexpr float kLen = 4.0f;
            // Top-left & bottom-right tiny engineering corner marks
            g.fillRect(r.getX() - 0.5f, r.getY() - 0.5f, kLen, 1.0f);
            g.fillRect(r.getX() - 0.5f, r.getY() - 0.5f, 1.0f, kLen);
            g.fillRect(r.getRight() - kLen + 0.5f, r.getBottom() - 0.5f, kLen, 1.0f);
            g.fillRect(r.getRight() - 0.5f, r.getBottom() - kLen + 0.5f, 1.0f, kLen);
        }
    }
} // namespace StudioTheme
