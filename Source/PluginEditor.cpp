#include "PluginEditor.h"

using namespace juce;

namespace pal
{
    const Colour cream      { 0xffe8e3d3 };
    const Colour creamDark  { 0xffd6d0bd };
    const Colour ink        { 0xff1e1d1a };
    const Colour inkSoft    { 0xff4a4842 };
    const Colour red        { 0xffc8321e };
    const Colour olive      { 0xff86846b };
    const Colour oliveDark  { 0xff5f5e4b };
    const Colour bakelite   { 0xff151413 };
    const Colour chrome     { 0xffc9c9c4 };
    const Colour meterFace  { 0xfff2ecd9 };
}

namespace
{
    Font labelFont (float h = 11.0f, bool bold = true)
    {
        return Font (FontOptions (h, bold ? Font::bold : Font::plain)).withExtraKerningFactor (0.08f);
    }

    void drawScrew (Graphics& g, Point<float> c, float r, float angle)
    {
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillEllipse (c.x - r + 0.8f, c.y - r + 1.2f, r * 2, r * 2);
        ColourGradient grad (Colour (0xfff4f4f0), c.x - r * 0.5f, c.y - r * 0.6f, Colour (0xff8d8d88), c.x + r, c.y + r, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        g.setColour (Colour (0xff5a5a56));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 0.7f);
        Path slot;
        slot.addRectangle (-r * 0.8f, -r * 0.13f, r * 1.6f, r * 0.26f);
        g.setColour (Colour (0xff4a4a46));
        g.fillPath (slot, AffineTransform::rotation (angle).translated (c));
    }

    // bakelite knob body (used by knobs and selectors)
    void drawBakelite (Graphics& g, Point<float> c, float r, bool fluted)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r + 2.0f, c.y - r + 3.5f, r * 2, r * 2);           // drop shadow on panel

        if (fluted)
        {
            Path flutes;
            const int n = 28;
            for (int i = 0; i < n; ++i)
            {
                const float a0 = MathConstants<float>::twoPi * (float) i / (float) n;
                const float a1 = a0 + MathConstants<float>::twoPi / (float) n * 0.55f;
                const float ro = r, ri = r * 0.92f;
                if (i == 0) flutes.startNewSubPath (c.x + ro * std::sin (a0), c.y - ro * std::cos (a0));
                else        flutes.lineTo (c.x + ro * std::sin (a0), c.y - ro * std::cos (a0));
                flutes.lineTo (c.x + ro * std::sin (a1), c.y - ro * std::cos (a1));
                const float a2 = a0 + MathConstants<float>::twoPi / (float) n;
                flutes.lineTo (c.x + ri * std::sin ((a1 + a2) * 0.5f), c.y - ri * std::cos ((a1 + a2) * 0.5f));
            }
            flutes.closeSubPath();
            g.setColour (pal::bakelite);
            g.fillPath (flutes);
        }
        else
        {
            g.setColour (pal::bakelite);
            g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
        }

        // skirt bevel
        ColourGradient skirt (Colour (0xff4a4744), c.x - r * 0.6f, c.y - r * 0.8f, Colour (0xff0a0a0a), c.x + r * 0.4f, c.y + r, false);
        g.setGradientFill (skirt);
        const float rs = r * 0.86f;
        g.fillEllipse (c.x - rs, c.y - rs, rs * 2, rs * 2);

        // cap
        const float rc = r * 0.66f;
        ColourGradient cap (Colour (0xff3d3a37), c.x - rc * 0.5f, c.y - rc * 0.7f, Colour (0xff0d0c0b), c.x + rc * 0.6f, c.y + rc, true);
        g.setGradientFill (cap);
        g.fillEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2);
        g.setColour (Colours::white.withAlpha (0.10f));
        g.drawEllipse (c.x - rc, c.y - rc, rc * 2, rc * 2, 1.0f);
        // specular glint
        g.setColour (Colours::white.withAlpha (0.12f));
        g.fillEllipse (c.x - rc * 0.55f, c.y - rc * 0.75f, rc * 0.7f, rc * 0.35f);
    }


    // walnut with seeded grain; vertical or horizontal
    void drawWood (Graphics& g, Rectangle<float> r, bool verticalGrain, int seed)
    {
        Random rnd (seed);
        ColourGradient base (Colour (0xff45260f), r.getX(), r.getY(), Colour (0xff2b1609), r.getRight(), r.getBottom(), false);
        base.addColour (0.5, Colour (0xff51301a));
        g.setGradientFill (base);
        g.fillRect (r);
        const float len = verticalGrain ? r.getHeight() : r.getWidth();
        const float across = verticalGrain ? r.getWidth() : r.getHeight();
        const int lines = (int) (across * 1.4f);
        for (int i = 0; i < lines; ++i)
        {
            const float off = rnd.nextFloat() * across, amp = 1.0f + rnd.nextFloat() * 4.0f;
            const float freq = 0.002f + rnd.nextFloat() * 0.01f, ph = rnd.nextFloat() * 6.28f;
            Path p;
            for (float t = 0; t <= len; t += 6.0f)
            {
                const float a = off + amp * std::sin (t * freq + ph) + 0.8f * std::sin (t * freq * 3.7f + ph * 2.0f);
                Point<float> pt = verticalGrain ? Point<float> (r.getX() + a, r.getY() + t) : Point<float> (r.getX() + t, r.getY() + a);
                if (t == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            const bool dark = rnd.nextFloat() < 0.65f;
            g.setColour ((dark ? Colour (0xff160a03) : Colour (0xff7d5230)).withAlpha (0.08f + rnd.nextFloat() * 0.22f));
            g.strokePath (p, PathStrokeType (0.5f + rnd.nextFloat() * 1.8f));
        }
        ColourGradient sheen (Colours::white.withAlpha (0.07f), r.getX(), r.getY(), Colours::transparentWhite,
                              verticalGrain ? r.getRight() : r.getX(), verticalGrain ? r.getY() : r.getBottom(), false);
        g.setGradientFill (sheen);
        g.fillRect (r);
    }

    // equal-width mitred frame around `outer`
    void drawWoodFrame (Graphics& g, Rectangle<float> outer, float t)
    {
        const auto in = outer.reduced (t);
        struct Piece { Path clip; Rectangle<float> r; bool vertical; int seed; };
        Path top, bottom, left, right;
        top.addQuadrilateral (outer.getX(), outer.getY(), outer.getRight(), outer.getY(), in.getRight(), in.getY(), in.getX(), in.getY());
        bottom.addQuadrilateral (in.getX(), in.getBottom(), in.getRight(), in.getBottom(), outer.getRight(), outer.getBottom(), outer.getX(), outer.getBottom());
        left.addQuadrilateral (outer.getX(), outer.getY(), in.getX(), in.getY(), in.getX(), in.getBottom(), outer.getX(), outer.getBottom());
        right.addQuadrilateral (in.getRight(), in.getY(), outer.getRight(), outer.getY(), outer.getRight(), outer.getBottom(), in.getRight(), in.getBottom());
        Piece pieces[] = { { top, outer.withHeight (t), false, 11 }, { bottom, outer.withTrimmedTop (outer.getHeight() - t), false, 23 },
                           { left, outer.withWidth (t), true, 37 }, { right, outer.withTrimmedLeft (outer.getWidth() - t), true, 41 } };
        for (auto& pc : pieces)
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (pc.clip);
            drawWood (g, pc.r, pc.vertical, pc.seed);
        }
        // mitre joints, outer edge and inner lip shadow
        g.setColour (Colours::black.withAlpha (0.45f));
        g.drawLine (outer.getX(), outer.getY(), in.getX(), in.getY(), 1.2f);
        g.drawLine (outer.getRight(), outer.getY(), in.getRight(), in.getY(), 1.2f);
        g.drawLine (outer.getX(), outer.getBottom(), in.getX(), in.getBottom(), 1.2f);
        g.drawLine (outer.getRight(), outer.getBottom(), in.getRight(), in.getBottom(), 1.2f);
        g.drawRect (outer, 1.5f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawRect (in.expanded (1.0f), 2.0f);
    }
}

// ===================================================================== look & feel
retro::LookAndFeel::LookAndFeel()
{
    setColour (BubbleComponent::backgroundColourId, pal::ink);
    setColour (BubbleComponent::outlineColourId, pal::ink);
    setColour (TooltipWindow::textColourId, pal::cream);
}
Font retro::LookAndFeel::getSliderPopupFont (Slider&) { return labelFont (15.0f); }
void retro::LookAndFeel::drawBubble (Graphics& g, BubbleComponent&, const Point<float>&, const Rectangle<float>& body)
{
    g.setColour (pal::ink.withAlpha (0.92f));
    g.fillRoundedRectangle (body, 3.0f);
}

// ===================================================================== Knob
retro::Knob::Knob (const String& l, bool lg, StringArray sc) : label (l), large (lg), scale (sc)
{
    setSliderStyle (RotaryHorizontalVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (large ? 300 : 200);
    setVelocityBasedMode (false);
}

void retro::Knob::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto labelArea = b.removeFromBottom (20.0f);
    const auto c = b.getCentre();
    const float scaleR = jmin (b.getWidth(), b.getHeight()) * 0.5f - 9.0f;
    const float r = scaleR * (large ? 0.64f : 0.70f);
    const auto rp = getRotaryParameters();
    const float pos = (float) valueToProportionOfLength (getValue());
    const float ang = rp.startAngleRadians + pos * (rp.endAngleRadians - rp.startAngleRadians);

    // printed scale on the panel
    g.setColour (pal::ink);
    const int ticks = large ? 51 : 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = rp.startAngleRadians + (float) i / (float) (ticks - 1) * (rp.endAngleRadians - rp.startAngleRadians);
        const bool major = large ? (i % 5 == 0) : true;
        const float r0 = large ? scaleR * (major ? 0.78f : 0.82f) : scaleR * 0.80f;
        const float r1 = scaleR * 0.88f;
        g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), major ? 1.2f : 0.7f);
        if (scale.isEmpty())
        {
            const bool numbered = large ? (i % 10 == 0) : (i % 2 == 0);
            if (numbered)
            {
                const float rn = scaleR * 1.0f;
                const int num = large ? i / 5 : i;
                g.setFont (labelFont (large ? 13.0f : 11.0f, false));
                g.drawText (String (num), Rectangle<float> (22, 13).withCentre ({ c.x + rn * std::sin (a), c.y - rn * std::cos (a) }),
                            Justification::centred, false);
            }
        }
    }
    for (int i = 0; i < scale.size(); ++i)
    {
        const float a = rp.startAngleRadians + (float) i / (float) jmax (1, scale.size() - 1) * (rp.endAngleRadians - rp.startAngleRadians);
        const float rn = scaleR * 1.0f;
        g.setFont (labelFont (10.5f, false));
        g.drawText (scale[i], Rectangle<float> (30, 13).withCentre ({ c.x + rn * std::sin (a), c.y - rn * std::cos (a) }),
                    Justification::centred, false);
    }

    if (large)
    {
        // brushed-metal vernier skirt
        const float rv = r * 1.18f;
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillEllipse (c.x - rv + 2, c.y - rv + 3, rv * 2, rv * 2);
        ColourGradient metal (Colour (0xfff0f0ec), c.x - rv, c.y - rv, Colour (0xff8a8a86), c.x + rv, c.y + rv, false);
        metal.addColour (0.5, Colour (0xffcfcfca));
        g.setGradientFill (metal);
        g.fillEllipse (c.x - rv, c.y - rv, rv * 2, rv * 2);
        g.setColour (Colour (0xff6a6a66));
        g.drawEllipse (c.x - rv, c.y - rv, rv * 2, rv * 2, 1.0f);
        g.setColour (pal::ink);
        for (int i = 0; i < 40; ++i)
        {
            const float a = ang + MathConstants<float>::twoPi * (float) i / 40.0f;
            const float r0 = rv * (i % 4 == 0 ? 0.80f : 0.88f);
            g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + rv * 0.97f * std::sin (a), c.y - rv * 0.97f * std::cos (a), 0.8f);
        }
        drawBakelite (g, c, r * 0.78f, true);
        // red index line on the skirt
        g.setColour (pal::red);
        g.drawLine (c.x + rv * 0.80f * std::sin (ang), c.y - rv * 0.80f * std::cos (ang),
                    c.x + rv * 0.99f * std::sin (ang), c.y - rv * 0.99f * std::cos (ang), 2.2f);
    }
    else
    {
        drawBakelite (g, c, r, true);
    }

    // pointer
    const float pr0 = r * (large ? 0.2f : 0.25f), pr1 = r * (large ? 0.74f : 0.86f);
    g.setColour (Colour (0xfff3efe2));
    g.drawLine (c.x + pr0 * std::sin (ang), c.y - pr0 * std::cos (ang), c.x + pr1 * std::sin (ang), c.y - pr1 * std::cos (ang), large ? 2.6f : 2.2f);

    g.setColour (pal::ink);
    g.setFont (labelFont (13.0f));
    g.drawText (label, labelArea, Justification::centred, false);
}

// ===================================================================== Selector
retro::Selector::Selector (const String& l, const StringArray& p) : label (l), positions (p)
{
    setSliderStyle (RotaryHorizontalVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    const float half = spread() * 0.5f;
    setRotaryParameters (MathConstants<float>::twoPi - half, MathConstants<float>::twoPi + half, true);
    setMouseDragSensitivity (120);
}

float retro::Selector::spread() const
{
    if (positions.size() <= 2) return degreesToRadians (64.0f);
    if (positions.size() >= 5) return degreesToRadians (270.0f);
    return jmin (MathConstants<float>::pi * 0.85f, degreesToRadians (42.0f) * (float) (positions.size() - 1));
}
Point<float> retro::Selector::knobCentre() const
{
    auto b = getLocalBounds().toFloat();
    b.removeFromBottom (20.0f);
    if (positions.size() >= 5) return b.getCentre();
    if (b.getHeight() > b.getWidth() * 1.4f)            // tall (2-row) cell: centre the knob + legends
        return { b.getCentreX(), b.getCentreY() + knobRadius() * 0.9f };
    return { b.getCentreX(), b.getBottom() - knobRadius() - 6.0f };
}
float retro::Selector::knobRadius() const
{
    const float m = jmin ((float) getWidth(), (float) getHeight() - 20.0f);
    if (positions.size() >= 5) return m * 0.22f;
    if (positions.size() == 4) return m * 0.215f;
    return m * 0.25f;
}
float retro::Selector::angleFor (int i) const
{
    const auto rp = getRotaryParameters();
    const int n = jmax (2, positions.size());
    return rp.startAngleRadians + (float) i / (float) (n - 1) * (rp.endAngleRadians - rp.startAngleRadians);
}

void retro::Selector::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto labelArea = b.removeFromBottom (20.0f);
    const auto c = knobCentre();
    const float r = knobRadius();
    const int idx = (int) std::lround (getValue() - getMinimum());

    // position legends with leader lines (like engraved selector plates)
    const float rl = r * 1.25f, rt = r * (positions.size() >= 5 ? 1.95f : 2.0f);
    for (int i = 0; i < positions.size(); ++i)
    {
        const float a = angleFor (i);
        const Point<float> p0 (c.x + rl * std::sin (a), c.y - rl * std::cos (a));
        const Point<float> p1 (c.x + (rt - 9) * std::sin (a), c.y - (rt - 9) * std::cos (a));
        g.setColour (pal::ink);
        g.drawLine ({ p0, p1 }, 1.0f);
        g.setFont (labelFont (12.0f, i == idx));
        g.setColour (i == idx ? pal::red : pal::ink);
        g.drawText (positions[i], Rectangle<float> (46, 14).withCentre ({ c.x + rt * std::sin (a), c.y - rt * std::cos (a) }),
                    Justification::centred, false);
    }

    // pointer-bar knob with red translucent jewel cap
    const float a = angleFor (idx);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r + 2, c.y - r + 3, r * 2, r * 2);
    Path bar;
    bar.addRoundedRectangle (-r * 0.36f, -r * 1.22f, r * 0.72f, r * 2.44f, r * 0.3f);
    bar.applyTransform (AffineTransform::rotation (a).translated (c));
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillPath (bar, AffineTransform::translation (2.0f, 3.0f));
    g.setColour (pal::bakelite);
    g.fillPath (bar);
    drawBakelite (g, c, r * 0.95f, true);
    // white index at the pointer tip
    g.setColour (Colour (0xfff3efe2));
    g.drawLine (c.x + r * 0.95f * std::sin (a), c.y - r * 0.95f * std::cos (a), c.x + r * 1.18f * std::sin (a), c.y - r * 1.18f * std::cos (a), 2.0f);
    // jewel
    const float rj = r * 0.48f;
    ColourGradient jewel (Colour (0xffff7a5c), c.x - rj * 0.4f, c.y - rj * 0.5f, Colour (0xff6b0f05), c.x + rj * 0.6f, c.y + rj * 0.8f, true);
    g.setGradientFill (jewel);
    g.fillEllipse (c.x - rj, c.y - rj, rj * 2, rj * 2);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.fillEllipse (c.x - rj * 0.5f, c.y - rj * 0.6f, rj * 0.55f, rj * 0.35f);

    g.setColour (pal::ink);
    g.setFont (labelFont (13.0f));
    g.drawText (label, labelArea, Justification::centred, false);
}

void retro::Selector::selectNext()
{
    setValue (getMinimum() + (((int) std::lround (getValue() - getMinimum()) + 1) % positions.size()), sendNotificationSync);
}

void retro::Selector::mouseUp (const MouseEvent& e)
{
    Slider::mouseUp (e);
    if (! e.mouseWasClicked()) return;
    const auto c = knobCentre();
    const auto p = e.position;
    const int n = positions.size();
    int next;
    if (p.getDistanceFrom (c) > knobRadius() * 1.3f)
    {   // clicked a legend: jump to the nearest position
        const float a = std::atan2 (p.x - c.x, -(p.y - c.y)) + MathConstants<float>::twoPi;
        next = 0; float best = 1e9f;
        for (int i = 0; i < n; ++i)
        {
            float d = std::abs (angleFor (i) - a);
            d = jmin (d, std::abs (angleFor (i) - a + MathConstants<float>::twoPi), std::abs (angleFor (i) - a - MathConstants<float>::twoPi));
            if (d < best) { best = d; next = i; }
        }
    }
    else
    {
        next = ((int) std::lround (getValue() - getMinimum()) + 1) % n;
    }
    setValue (getMinimum() + next, sendNotificationSync);
}

// ===================================================================== PushButton (momentary)
retro::PushButton::PushButton (const String& l) : label (l)
{
    setSliderStyle (LinearVertical);
    setTextBoxStyle (NoTextBox, true, 0, 0);
}
void retro::PushButton::mouseDown (const MouseEvent&) { setValue (getMaximum(), sendNotificationSync); }
void retro::PushButton::mouseUp (const MouseEvent&)   { setValue (getMinimum(), sendNotificationSync); }

void retro::PushButton::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto labelArea = b.removeFromBottom (20.0f);
    const auto c = b.getCentre();
    const bool down = getValue() > (getMinimum() + getMaximum()) * 0.5;
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.26f;

    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillEllipse (c.x - r + 1.5f, c.y - r + 2.0f, r * 2, r * 2);
    g.setGradientFill (ColourGradient (Colour (0xfff2f2ee), c.x - r, c.y - r, Colour (0xff7c7c77), c.x + r, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    const float ri = r * 0.62f;
    g.setColour (Colour (0xff050505));
    g.fillEllipse (c.x - ri - 1, c.y - ri - 1, ri * 2 + 2, ri * 2 + 2);
    const float off = down ? 1.0f : 0.0f;
    g.setGradientFill (ColourGradient (down ? Colour (0xff1c1b1a) : Colour (0xff4a4744), c.x - ri, c.y - ri,
                                       Colour (0xff0d0c0b), c.x + ri, c.y + ri, false));
    g.fillEllipse (c.x - ri * 0.86f + off, c.y - ri * 0.86f + off, ri * 1.72f, ri * 1.72f);

    g.setColour (pal::ink);
    g.setFont (labelFont (13.0f));
    g.drawText (label, labelArea, Justification::centred, false);
}

// ===================================================================== Lamp
retro::Lamp::Lamp (const String& l, Colour c) : label (l), lens (c) {}
void retro::Lamp::setOn (bool b) { if (b != on) { on = b; repaint(); } }

void retro::Lamp::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto labelArea = b.removeFromBottom (16.0f);
    const auto c = b.getCentre();
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.30f;

    if (on)
    {
        ColourGradient glow (lens.withAlpha (0.55f), c.x, c.y, lens.withAlpha (0.0f), c.x + r * 2.2f, c.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (c.x - r * 2.2f, c.y - r * 2.2f, r * 4.4f, r * 4.4f);
    }
    g.setGradientFill (ColourGradient (Colour (0xfff2f2ee), c.x - r, c.y - r, Colour (0xff6f6f6a), c.x + r, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    const float rl = r * 0.7f;
    auto lensCol = on ? lens.brighter (0.3f) : lens.darker (1.6f).withSaturation (0.4f);
    g.setGradientFill (ColourGradient (on ? Colours::white : lensCol.brighter (0.4f), c.x - rl * 0.3f, c.y - rl * 0.4f,
                                       lensCol, c.x + rl, c.y + rl, true));
    g.fillEllipse (c.x - rl, c.y - rl, rl * 2, rl * 2);

    g.setColour (pal::ink);
    g.setFont (labelFont (12.0f));
    g.drawText (label, labelArea, Justification::centred, false);
}

// ===================================================================== Meter
retro::Meter::Meter (const String& t, bool bi) : title (t), bipolar (bi) { setOpaque (false); }
void retro::Meter::setTarget (float v) { target = v; }

void retro::Meter::tick()
{
    // mechanical needle: spring + damping
    const float k = 0.22f, damp = 0.62f;
    velocity = velocity * damp + (target - value) * k;
    value += velocity;
    repaint();
}

void retro::Meter::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);

    // bakelite bezel
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (b.translated (2.5f, 4.0f), 10.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3a3835), b.getX(), b.getY(), Colour (0xff0e0d0c), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (b.reduced (1.0f), 10.0f, 1.0f);
    for (auto p : { b.getTopLeft() + Point<float> (9, 9), b.getTopRight() + Point<float> (-9, 9),
                    b.getBottomLeft() + Point<float> (9, -9), b.getBottomRight() + Point<float> (-9, -9) })
        drawScrew (g, p, 3.2f, 0.7f);

    // face window
    auto face = b.reduced (16.0f, 12.0f);
    face.removeFromBottom (face.getHeight() * 0.24f);
    g.setColour (pal::meterFace);
    g.fillRect (face);
    {   // slight shadow at top of glass
        ColourGradient sh (Colours::black.withAlpha (0.25f), face.getX(), face.getY(), Colours::transparentBlack, face.getX(), face.getY() + 14, false);
        g.setGradientFill (sh);
        g.fillRect (face);
    }

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (face.toNearestInt());

    const Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.42f);
    const float R = face.getHeight() * 1.05f;
    const float a0 = degreesToRadians (-48.0f), a1 = degreesToRadians (48.0f);
    auto angleOf = [&] (float x01) { return a0 + x01 * (a1 - a0); };
    auto pt = [&] (float a, float rr) { return Point<float> (pivot.x + rr * std::sin (a), pivot.y - rr * std::cos (a)); };

    // scale arc
    Path arc;
    arc.addCentredArc (pivot.x, pivot.y, R * 0.80f, R * 0.80f, 0, a0, a1, true);
    g.setColour (pal::ink);
    g.strokePath (arc, PathStrokeType (1.2f));

    g.setFont (labelFont (12.0f, false));
    if (! bipolar)
    {
        // dBFS-style scale: -30 .. +3
        const float marks[] = { -30, -20, -10, -6, -3, 0, 3 };
        auto x01 = [] (float db) { return std::pow (std::pow (10.0f, db / 20.0f) / 1.4125f, 0.5f); };
        Path redArc;
        redArc.addCentredArc (pivot.x, pivot.y, R * 0.83f, R * 0.83f, 0, angleOf (x01 (0)), a1, true);
        g.setColour (pal::red);
        g.strokePath (redArc, PathStrokeType (5.0f));
        for (float db : marks)
        {
            const float a = angleOf (x01 (db));
            g.setColour (db >= 0 ? pal::red : pal::ink);
            g.drawLine ({ pt (a, R * 0.80f), pt (a, R * 0.89f) }, 1.3f);
            g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (34, 14).withCentre (pt (a, R * 0.97f)), Justification::centred, false);
        }
        for (int i = 0; i <= 20; ++i)
            g.setColour (pal::ink), g.drawLine ({ pt (angleOf ((float) i / 20.0f), R * 0.80f), pt (angleOf ((float) i / 20.0f), R * 0.84f) }, 0.6f);
    }
    else
    {
        for (int i = 0; i <= 10; ++i)
        {
            const float a = angleOf ((float) i / 10.0f);
            g.setColour (i == 5 ? pal::red : pal::ink);
            g.drawLine ({ pt (a, R * 0.80f), pt (a, R * (i % 5 == 0 ? 0.90f : 0.86f)) }, i % 5 == 0 ? 1.4f : 0.8f);
        }
        g.setColour (pal::ink);
        g.drawText ("-", Rectangle<float> (20, 12).withCentre (pt (a0, R * 0.96f)), Justification::centred, false);
        g.drawText ("0", Rectangle<float> (20, 12).withCentre (pt (0, R * 0.96f)), Justification::centred, false);
        g.drawText ("+", Rectangle<float> (20, 12).withCentre (pt (a1, R * 0.96f)), Justification::centred, false);
    }
    g.setColour (pal::ink);
    g.setFont (labelFont (14.0f));
    g.drawText (title, Rectangle<float> (face.getX(), pivot.y - R * 0.64f, face.getWidth(), 18), Justification::centred, false);
    g.setFont (labelFont (9.5f, false));
    g.setColour (pal::inkSoft);
    g.drawText (bipolar ? "MODULATION" : "dB FULL SCALE", Rectangle<float> (face.getX(), pivot.y - R * 0.49f, face.getWidth(), 12), Justification::centred, false);

    // needle
    float x = bipolar ? jlimit (-1.1f, 1.1f, value) * 0.5f + 0.5f : jlimit (0.0f, 1.05f, value);
    const float a = angleOf (x);
    g.setColour (Colours::black.withAlpha (0.18f));
    g.drawLine ({ pt (a, R * 0.35f).translated (2.5f, 2.0f), pt (a, R * 0.91f).translated (2.5f, 2.0f) }, 1.6f);
    g.setColour (Colour (0xffd9431f));
    g.drawLine ({ pt (a, R * 0.35f), pt (a, R * 0.92f) }, 1.6f);
    g.restoreState();

    // lower bakelite plate with zero-adjust screw
    auto lower = b.reduced (16.0f, 12.0f);
    lower = lower.removeFromBottom (lower.getHeight() * 0.24f);
    drawScrew (g, lower.getCentre(), 6.0f, 2.2f);
}

// ===================================================================== LatchButton (HOLD)
retro::LatchButton::LatchButton (const String& l) : label (l)
{
    setSliderStyle (LinearVertical);
    setTextBoxStyle (NoTextBox, true, 0, 0);
}
void retro::LatchButton::mouseDown (const MouseEvent&)
{
    const bool on = getValue() > (getMinimum() + getMaximum()) * 0.5;
    setValue (on ? getMinimum() : getMaximum(), sendNotificationSync);
}

static void drawSquareButton (Graphics& g, Rectangle<float> b, const String& label, bool on, bool pressed,
                              Colour lampColour, float scale)
{
    auto labelArea = b.removeFromBottom (22.0f);
    const float side = jmin (b.getWidth() * 0.62f, b.getHeight() * 0.58f) * scale;
    auto lampArea = b.removeFromTop (b.getHeight() * 0.28f);
    auto btn = Rectangle<float> (side, side).withCentre (b.getCentre());

    // lamp
    const auto lc = lampArea.getCentre();
    const float lr = jmin (lampArea.getHeight() * 0.32f, 11.0f * scale);
    if (on)
    {
        g.setGradientFill (ColourGradient (lampColour.withAlpha (0.55f), lc.x, lc.y, lampColour.withAlpha (0.0f), lc.x + lr * 2.6f, lc.y, true));
        g.fillEllipse (lc.x - lr * 2.6f, lc.y - lr * 2.6f, lr * 5.2f, lr * 5.2f);
    }
    g.setGradientFill (ColourGradient (Colour (0xfff2f2ee), lc.x - lr, lc.y - lr, Colour (0xff6f6f6a), lc.x + lr, lc.y + lr, false));
    g.fillEllipse (lc.x - lr, lc.y - lr, lr * 2, lr * 2);
    const float ll = lr * 0.7f;
    auto lens = on ? lampColour.brighter (0.3f) : lampColour.darker (1.6f).withSaturation (0.4f);
    g.setGradientFill (ColourGradient (on ? Colours::white : lens.brighter (0.4f), lc.x - ll * 0.3f, lc.y - ll * 0.4f, lens, lc.x + ll, lc.y + ll, true));
    g.fillEllipse (lc.x - ll, lc.y - ll, ll * 2, ll * 2);

    // chrome bezel + black cap
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (btn.translated (2.0f, 3.0f), 6.0f);
    g.setGradientFill (ColourGradient (Colour (0xfff2f2ee), btn.getX(), btn.getY(), Colour (0xff7c7c77), btn.getRight(), btn.getBottom(), false));
    g.fillRoundedRectangle (btn, 6.0f);
    auto cap = btn.reduced (side * 0.12f);
    g.setColour (Colour (0xff050505));
    g.fillRoundedRectangle (cap.expanded (1.5f), 4.0f);
    if (pressed) cap = cap.translated (1.0f, 1.5f).reduced (1.0f);
    g.setGradientFill (ColourGradient (pressed ? Colour (0xff1c1b1a) : Colour (0xff45423f), cap.getX(), cap.getY(),
                                       Colour (0xff0d0c0b), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 4.0f);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (cap, 4.0f, 1.0f);

    g.setColour (pal::ink);
    g.setFont (labelFont (13.0f));
    g.drawText (label, labelArea, Justification::centred, false);
}

void retro::LatchButton::paint (Graphics& g)
{
    const bool on = getValue() > (getMinimum() + getMaximum()) * 0.5;
    drawSquareButton (g, getLocalBounds().toFloat(), label, on, on, pal::red, 1.25f);
}

// ===================================================================== ActionButton (WRITE / MANUAL)
retro::ActionButton::ActionButton (const String& l) : label (l) {}
void retro::ActionButton::setLit (bool b) { if (b != lit) { lit = b; repaint(); } }
void retro::ActionButton::mouseDown (const MouseEvent&) { pressed = true; repaint(); }
void retro::ActionButton::mouseUp (const MouseEvent& e)
{
    pressed = false; repaint();
    if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
}
void retro::ActionButton::paint (Graphics& g)
{
    drawSquareButton (g, getLocalBounds().toFloat(), label, lit, pressed, Colour (0xffffa53a), 1.0f);
}

// ===================================================================== LED display
void retro::LedDisplay::set (const String& t, bool d, bool v)
{
    if (t != text || d != dot || v != visible) { text = t; dot = d; visible = v; repaint(); }
}

void retro::LedDisplay::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (b.translated (2, 3), 6.0f);
    g.setGradientFill (ColourGradient (Colour (0xfff2f2ee), b.getX(), b.getY(), Colour (0xff7c7c77), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 6.0f);
    auto win = b.reduced (8.0f);
    g.setColour (Colour (0xff1a0604));
    g.fillRoundedRectangle (win, 3.0f);

    // seven-segment digits: segments a b c d e f g
    static const std::map<juce_wchar, int> segs {
        { '0', 0b1111110 }, { '1', 0b0110000 }, { '2', 0b1101101 }, { '3', 0b1111001 }, { '4', 0b0110011 },
        { '5', 0b1011011 }, { '6', 0b1011111 }, { '7', 0b1110000 }, { '8', 0b1111111 }, { '9', 0b1111011 },
        { '-', 0b0000001 }, { ' ', 0 } };
    const Colour on (0xffff3a1f), off (0xff3a0f08);
    const float dh = win.getHeight() * 0.72f, dw = dh * 0.55f, th = dh * 0.12f;
    const float gap = dw * 0.55f;
    const float totalW = dw * 2 + gap;
    float x0 = win.getCentreX() - totalW / 2;
    const float y0 = win.getCentreY() - dh / 2;

    auto drawDigit = [&] (float x, juce_wchar ch, bool dp)
    {
        const int m = segs.count (ch) ? segs.at (ch) : 0;
        const float sk = dh * 0.08f;   // slant
        auto seg = [&] (int bit, float ax, float ay, float bx, float by)
        {
            const bool lit = visible && (m >> (6 - bit) & 1);
            auto skx = [&] (float px, float py) { return px + sk * (1.0f - (py - y0) / dh); };
            Path p;
            p.startNewSubPath (skx (ax, ay), ay);
            p.lineTo (skx (bx, by), by);
            g.setColour (lit ? on : off);
            g.strokePath (p, PathStrokeType (th, PathStrokeType::mitered, PathStrokeType::rounded));
            if (lit)
            {
                g.setColour (on.withAlpha (0.18f));
                g.strokePath (p, PathStrokeType (th * 2.4f, PathStrokeType::mitered, PathStrokeType::rounded));
            }
        };
        const float l = x + th * 0.6f, r = x + dw - th * 0.6f, t = y0 + th * 0.6f, mid = y0 + dh / 2, bt = y0 + dh - th * 0.6f;
        const float p = th * 0.9f;
        seg (0, l + p, t, r - p, t);
        seg (1, r, t + p, r, mid - p);
        seg (2, r, mid + p, r, bt - p);
        seg (3, l + p, bt, r - p, bt);
        seg (4, l, mid + p, l, bt - p);
        seg (5, l, t + p, l, mid - p);
        seg (6, l + p, mid, r - p, mid);
        const float dr = th * 0.6f;
        g.setColour (dp && visible ? on : off);
        g.fillEllipse (x + dw + gap * 0.25f - dr, bt - dr, dr * 2, dr * 2);
    };
    drawDigit (x0, text.length() > 0 ? text[0] : ' ', false);
    drawDigit (x0 + dw + gap, text.length() > 1 ? text[1] : ' ', dot);

    // glass glare
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), win.getX(), win.getY(), Colours::transparentWhite, win.getX(), win.getCentreY(), false));
    g.fillRoundedRectangle (win, 3.0f);
}

// ===================================================================== Chassis
namespace layout
{
    constexpr int frame = 64;           // wooden frame, same on all sides
    constexpr int ear = 120;            // rack ear width
    constexpr int cw = 166, ch = 165;   // control cell
    constexpr int bigW = 290;           // VCF frequency column
    constexpr int meterW = 285;
    constexpr int pad = 12, titleH = 34;
}

template <typename T>
T* Chassis::add (const String& section, int col, int row, std::unique_ptr<T> c, const String& paramId, int colSpan, int rowSpan)
{
    T* raw = c.get();
    addAndMakeVisible (*c);
    Item it;
    it.section = section; it.col = col; it.row = row; it.colSpan = colSpan; it.rowSpan = rowSpan; it.paramId = paramId;
    if constexpr (std::is_base_of_v<Slider, T>)
    {
        Slider* s = raw;
        it.slider = s;
        if (paramId.isNotEmpty())
        {
            s->setPopupDisplayEnabled (dynamic_cast<retro::Knob*> (s) != nullptr, true, this);
            attachments.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, *s));
            if (auto* rp = proc.apvts.getParameter (paramId))
                s->setDoubleClickReturnValue (true, rp->convertFrom0to1 (rp->getDefaultValue()));
        }
    }
    it.comp = std::move (c);
    items.push_back (std::move (it));
    return raw;
}

Chassis::Chassis (VodaProcessor& p) : proc (p)
{
    using namespace retro;
    auto choicesOf = [&] (const char* id) {
        if (auto* c = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id))) return c->choices;
        return StringArray();
    };
    const StringArray onOff { "OFF", "ON" };

    // ---- row 1
    display = add ("MEMORY", 0, 0, std::make_unique<LedDisplay>(), {}, 2, 1);
    writeBtn = add ("MEMORY", 2, 0, std::make_unique<ActionButton> ("WRITE"));
    bankSel = add ("MEMORY", 0, 1, std::make_unique<Selector> ("BANK", StringArray { "1", "2", "3", "4", "5", "6", "7" }));
    patchSel = add ("MEMORY", 1, 1, std::make_unique<Selector> ("PATCH", StringArray { "1", "2", "3", "4", "5", "6", "7", "8" }));
    manualBtn = add ("MEMORY", 2, 1, std::make_unique<ActionButton> ("MANUAL"));
    bankSel->setRange (0, VodaProcessor::numBanks - 1, 1);
    patchSel->setRange (0, VodaProcessor::numPatches - 1, 1);
    bankSel->onValueChange = patchSel->onValueChange = [this] { memorySelectorsChanged(); };
    writeBtn->onClick = [this]
    {
        if (! writeArmed) { writeArmed = true; return; }
        proc.writeSlot (selectedSlot());
        writeArmed = false;
    };
    manualBtn->onClick = [this]
    {
        if (writeArmed) { writeArmed = false; return; }   // cancel write
        proc.setManual();
    };

    add ("ARPEGGIO", 0, 0, std::make_unique<Selector> ("ARP", onOff), "arpOn");
    add ("ARPEGGIO", 1, 0, std::make_unique<Selector> ("MODE", StringArray { "UP", "U&D", "DOWN" }), "arpMode");
    add ("ARPEGGIO", 2, 0, std::make_unique<Selector> ("RANGE", choicesOf ("arpRange")), "arpRange");
    add ("ARPEGGIO", 0, 1, std::make_unique<Knob> ("RATE"), "arpRate");
    add ("ARPEGGIO", 1, 1, std::make_unique<Selector> ("CLOCK", StringArray { "INT", "HOST" }), "arpSync");
    arpLamp = add ("ARPEGGIO", 2, 1, std::make_unique<Lamp> ("STEP", Colour (0xffff4a2e)));

    add ("LFO", 0, 0, std::make_unique<Knob> ("RATE"), "lfoRate");
    add ("LFO", 1, 0, std::make_unique<Knob> ("DELAY TIME"), "lfoDelay");
    add ("LFO", 0, 1, std::make_unique<Selector> ("TRIG MODE", StringArray { "AUTO", "MAN" }), "lfoTrigMode");
    add ("LFO", 1, 1, std::make_unique<PushButton> ("TRIGGER"), "lfoTrigger");

    // ---- row 2
    add ("DCO", 0, 0, std::make_unique<Selector> ("RANGE", choicesOf ("range")), "range");
    add ("DCO", 0, 1, std::make_unique<Selector> ("PWM MODE", choicesOf ("pwmMode")), "pwmMode");
    add ("DCO", 1, 0, std::make_unique<Knob> ("LFO"), "dcoLfo");
    add ("DCO", 1, 1, std::make_unique<Knob> ("PWM"), "pwm");
    add ("DCO", 2, 0, std::make_unique<Selector> ("PULSE", onOff), "pulseOn");
    add ("DCO", 2, 1, std::make_unique<Selector> ("SAW", onOff), "sawOn");
    add ("DCO", 3, 0, std::make_unique<Selector> ("SUB", onOff), "subOn");
    add ("DCO", 3, 1, std::make_unique<Knob> ("SUB OSC"), "subLevel");
    add ("DCO", 4, 0, std::make_unique<Knob> ("NOISE"), "noiseLevel");

    add ("HPF", 0, 0, std::make_unique<Selector> ("FREQ", StringArray { "0", "1", "2", "3" }), "hpf", 1, 2);

    add ("VCF", 0, 0, std::make_unique<Knob> ("FREQ", true), "cutoff", 1, 2);
    add ("VCF", 1, 0, std::make_unique<Knob> ("RES"), "resonance");
    add ("VCF", 2, 0, std::make_unique<Knob> ("ENV"), "envAmount");
    add ("VCF", 3, 0, std::make_unique<Selector> ("ENV POL", StringArray { "NORM", "INV" }), "envPolarity");
    add ("VCF", 1, 1, std::make_unique<Knob> ("LFO"), "vcfLfo");
    add ("VCF", 2, 1, std::make_unique<Knob> ("KYBD"), "kybd");

    // ---- row 3
    add ("VCA", 0, 0, std::make_unique<Selector> ("MODE", StringArray { "ENV", "GATE" }), "vcaMode");
    add ("VCA", 0, 1, std::make_unique<Knob> ("LEVEL", false, StringArray { "-5", "-3", "-1", "+1", "+3", "+5" }), "vcaLevel");

    add ("ENV", 0, 0, std::make_unique<Knob> ("A"), "attack");
    add ("ENV", 1, 0, std::make_unique<Knob> ("D"), "decay");
    add ("ENV", 0, 1, std::make_unique<Knob> ("S"), "sustain");
    add ("ENV", 1, 1, std::make_unique<Knob> ("R"), "release");

    add ("CHORUS", 0, 0, std::make_unique<Selector> ("MODE", StringArray { "OFF", "I", "II", "I+II" }), "chorus", 1, 2);

    add ("CONTROLLERS", 0, 0, std::make_unique<Knob> ("VOLUME"), "master");
    add ("CONTROLLERS", 1, 0, std::make_unique<Knob> ("TUNE", false, StringArray { "-50", "0", "+50" }), "tune");
    add ("CONTROLLERS", 2, 0, std::make_unique<Knob> ("KEY TRANS", false, StringArray { "-12", "-6", "0", "+6", "+12" }), "transpose");
    add ("CONTROLLERS", 0, 1, std::make_unique<Selector> ("OCTAVE", StringArray { "DOWN", "NORM", "UP" }), "octave");
    add ("CONTROLLERS", 1, 1, std::make_unique<Knob> ("BEND DCO", false, StringArray { "0", "3", "6", "9", "12" }), "bendRange");
    add ("CONTROLLERS", 2, 1, std::make_unique<Knob> ("BEND VCF"), "bendVcf");

    add ("HOLD", 0, 0, std::make_unique<LatchButton> ("HOLD"), "hold", 1, 2);

    zoomSel = std::make_unique<Selector> ("ZOOM", StringArray { "50", "75", "100", "125", "150" }).release();
    addAndMakeVisible (zoomSel);
    zoomSel->setRange (0, 4, 1);
    zoomSel->setValue (proc.zoomIndex, dontSendNotification);
    zoomSel->onValueChange = [this] { if (onZoom) onZoom ((int) zoomSel->getValue()); };

    addAndMakeVisible (outMeter);
    addAndMakeVisible (lfoMeter);
    addAndMakeVisible (powerLamp);
    powerLamp.setOn (true);

    // column widths (default cw)
    colWidths["MEMORY"] = { layout::cw, layout::cw, layout::cw };
    colWidths["VCF"] = { layout::bigW, layout::cw, layout::cw, layout::cw };
    colWidths["MONITOR"] = { layout::meterW, layout::meterW };

    setSize (designW, designH);
    updateLive();
}

int Chassis::selectedSlot() const
{
    return (int) bankSel->getValue() * VodaProcessor::numPatches + (int) patchSel->getValue();
}

void Chassis::memorySelectorsChanged()
{
    if (syncing) return;
    if (writeArmed) return;           // choosing the target slot for WRITE
    proc.loadSlot (selectedSlot());
}

void Chassis::layoutRow (const StringArray& order, Rectangle<int> area)
{
    using namespace layout;
    auto widthsOf = [&] (const String& s)
    {
        if (colWidths.count (s)) return colWidths[s];
        int cols = 0;
        for (auto& it : items) if (it.section == s) cols = jmax (cols, it.col + it.colSpan);
        return std::vector<int> ((size_t) jmax (1, cols), cw);
    };
    int total = 0;
    for (auto& s : order) { for (int w : widthsOf (s)) total += w; total += 2 * pad; }
    const int extra = jmax (0, (area.getWidth() - total) / order.size());

    int x = area.getX();
    for (auto& s : order)
    {
        auto widths = widthsOf (s);
        int natural = 2 * pad; for (int w : widths) natural += w;
        const int w = natural + extra;
        Rectangle<int> box (x, area.getY(), w, area.getHeight());
        sectionBoxes.push_back ({ s, box });

        auto content = box.withTrimmedTop (titleH);
        const int cx0 = box.getX() + (w - (natural - 2 * pad)) / 2;
        const int cy0 = content.getY() + (content.getHeight() - 2 * ch) / 2;
        auto colX = [&] (int c) { int xx = cx0; for (int i = 0; i < c; ++i) xx += widths[(size_t) i]; return xx; };

        for (auto& it : items)
        {
            if (it.section != s) continue;
            const int x0 = colX (it.col), x1 = colX (it.col + it.colSpan);
            Rectangle<int> cell (x0, cy0 + it.row * ch, x1 - x0, it.rowSpan * ch);
            if (dynamic_cast<retro::LedDisplay*> (it.comp.get())) cell = cell.reduced (16, 34);
            else if (dynamic_cast<retro::Lamp*> (it.comp.get())) cell = cell.withSizeKeepingCentre (70, 80);
            else cell = cell.reduced (4);
            it.comp->setBounds (cell);
        }
        if (s == "MONITOR")
        {
            const int mh = 210;
            outMeter.setBounds (colX (0) + 6, content.getCentreY() - mh / 2, widths[0] - 12, mh);
            lfoMeter.setBounds (colX (1) + 6, content.getCentreY() - mh / 2, widths[1] - 12, mh);
        }
        x += w;
    }
}

void Chassis::resized()
{
    using namespace layout;
    rackRect = getLocalBounds().reduced (frame);
    panelRect = rackRect.reduced (ear, 0);
    auto inner = panelRect.reduced (20, 12);

    auto header = inner.removeFromTop (80);
    nameplate = header.withWidth (420).withHeight (72).translated (14, 2);
    powerLamp.setBounds (nameplate.getRight() + 30, nameplate.getY(), 70, 72);
    slotNameBox = Rectangle<int> (powerLamp.getRight() + 40, nameplate.getY() + 14, 560, 44);
    zoomSel->setBounds (header.getRight() - 150, header.getY() - 2, 140, 80);

    sectionBoxes.clear();
    const int rowH = (inner.getHeight() - 8) / 3;
    layoutRow ({ "MEMORY", "ARPEGGIO", "LFO", "MONITOR" }, inner.removeFromTop (rowH));
    inner.removeFromTop (4);
    layoutRow ({ "DCO", "HPF", "VCF" }, inner.removeFromTop (rowH));
    inner.removeFromTop (4);
    layoutRow ({ "VCA", "ENV", "CHORUS", "CONTROLLERS", "HOLD" }, inner.removeFromTop (rowH));

    background = {};
}

void Chassis::renderBackground()
{
    using namespace layout;
    const float s = 1.6f;
    background = Image (Image::ARGB, (int) (designW * s), (int) (designH * s), true);
    Graphics g (background);
    g.addTransform (AffineTransform::scale (s));
    const auto full = Rectangle<float> (0, 0, (float) designW, (float) designH);
    drawWoodFrame (g, full, (float) frame);

    // ---------- one-piece rack front: olive ears + cream centre
    const auto rk = rackRect.toFloat();
    g.setGradientFill (ColourGradient (pal::olive.brighter (0.12f), 0, rk.getY(), pal::oliveDark, 0, rk.getBottom(), false));
    g.fillRect (rk);
    {
        Random rnd (7);
        for (int i = 0; i < 6000; ++i)
        {
            g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f));
            g.fillRect (rk.getX() + rnd.nextFloat() * rk.getWidth(), rk.getY() + rnd.nextFloat() * rk.getHeight(), 1.3f, 1.3f);
        }
    }
    g.setColour (Colours::white.withAlpha (0.22f));
    g.drawRect (rk.reduced (1.5f), 1.5f);

    for (int side = 0; side < 2; ++side)
    {
        const float ex = side == 0 ? rk.getX() : rk.getRight() - ear;
        // mounting slots (3 per ear at 6U)
        const float slotX = side == 0 ? ex + 34 : ex + ear - 34;
        for (float yy : { rk.getY() + 70.0f, rk.getCentreY(), rk.getBottom() - 70.0f })
        {
            auto slot = Rectangle<float> (40, 18).withCentre ({ slotX, yy });
            g.setColour (Colour (0xff141412));
            g.fillRoundedRectangle (slot, 9.0f);
            g.setColour (Colours::white.withAlpha (0.25f));
            g.drawLine (slot.getX() + 8, slot.getBottom() + 1, slot.getRight() - 8, slot.getBottom() + 1, 1.0f);
        }
    }

    // ---------- cream centre panel
    auto pr = panelRect.toFloat().reduced (0, 10);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (pr.expanded (2.0f), 5.0f);
    g.setGradientFill (ColourGradient (pal::cream.brighter (0.04f), pr.getX(), pr.getY(), pal::creamDark, pr.getRight(), pr.getBottom(), false));
    g.fillRoundedRectangle (pr, 4.0f);
    {
        Random rnd (3);
        for (int i = 0; i < 14000; ++i)
        {
            g.setColour ((rnd.nextBool() ? Colours::white : Colour (0xff6b604a)).withAlpha (0.045f));
            g.fillRect (pr.getX() + rnd.nextFloat() * pr.getWidth(), pr.getY() + rnd.nextFloat() * pr.getHeight(), 1.0f, 1.0f);
        }
    }
    for (auto c : { pr.getTopLeft() + Point<float> (16, 16), pr.getTopRight() + Point<float> (-16, 16),
                    pr.getBottomLeft() + Point<float> (16, -16), pr.getBottomRight() + Point<float> (-16, -16) })
        drawScrew (g, c, 7.0f, c.x * 0.37f);

    // ---------- nameplate
    {
        auto np = nameplate.toFloat();
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (np.translated (2.0f, 3.0f), 6.0f);
        g.setGradientFill (ColourGradient (Colour (0xfff4f4f0), np.getX(), np.getY(), Colour (0xff7d7d78), np.getRight(), np.getBottom(), false));
        g.fillRoundedRectangle (np, 6.0f);
        auto ip = np.reduced (5.0f);
        g.setGradientFill (ColourGradient (Colour (0xff2b2a28), ip.getX(), ip.getY(), Colour (0xff0b0b0a), ip.getX(), ip.getBottom(), false));
        g.fillRoundedRectangle (ip, 4.0f);
        g.setColour (pal::cream);
        g.setFont (Font (FontOptions (46.0f, Font::bold)).withExtraKerningFactor (0.30f));
        // faux-heavy: draw twice with a hair offset for an extra-bold stamped look
        auto nameArea = ip.withTrimmedBottom (24).translated (0, 4);
        g.drawText ("VODA", nameArea, Justification::centred, false);
        g.drawText ("VODA", nameArea.translated (0.8f, 0), Justification::centred, false);
        g.setFont (labelFont (12.5f, true));
        g.setColour (pal::cream.withAlpha (0.85f));
        g.drawText ("SIX VOICE  POLYPHONIC  SYNTHESIZER", ip.withTrimmedTop (ip.getHeight() - 26), Justification::centred, false);
    }

    // ---------- section legends + engraved rules
    for (auto& sb : sectionBoxes)
    {
        auto r = sb.bounds.toFloat();
        const float ty = r.getY() + 13.0f;
        g.setFont (labelFont (15.0f));
        const float tw = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), sb.title) + 22.0f;
        const bool red = sb.title == "VCF" || sb.title == "DCO" || sb.title == "MEMORY" || sb.title == "HOLD";
        g.setColour (red ? pal::red : pal::ink);
        g.drawText (sb.title, Rectangle<float> (r.getCentreX() - tw / 2, ty - 10, tw, 20), Justification::centred, false);
        g.setColour (pal::ink);
        const float l = r.getX() + 14, rr = r.getRight() - 14;
        g.drawLine (l, ty, r.getCentreX() - tw / 2, ty, 1.2f);
        g.drawLine (r.getCentreX() + tw / 2, ty, rr, ty, 1.2f);
        g.drawLine (l, ty, l, ty + 11, 1.2f);
        g.drawLine (rr, ty, rr, ty + 11, 1.2f);
    }
    // separators between sections and rows
    for (size_t i = 0; i + 1 < sectionBoxes.size(); ++i)
    {
        auto a = sectionBoxes[i].bounds, b = sectionBoxes[i + 1].bounds;
        if (a.getY() != b.getY()) continue;
        const float x = (float) a.getRight();
        g.setColour (Colours::black.withAlpha (0.22f));
        g.drawLine (x - 0.5f, (float) a.getY() + 34, x - 0.5f, (float) a.getBottom() - 8, 1.0f);
        g.setColour (Colours::white.withAlpha (0.6f));
        g.drawLine (x + 0.5f, (float) a.getY() + 34, x + 0.5f, (float) a.getBottom() - 8, 1.0f);
    }
    std::set<int> rowTops;
    for (auto& sb : sectionBoxes) rowTops.insert (sb.bounds.getY());
    for (int y : rowTops)
    {
        const float yy = (float) y - 6.0f;
        g.setColour (Colours::black.withAlpha (0.22f));
        g.drawLine (pr.getX() + 30, yy, pr.getRight() - 30, yy, 1.0f);
        g.setColour (Colours::white.withAlpha (0.6f));
        g.drawLine (pr.getX() + 30, yy + 1, pr.getRight() - 30, yy + 1, 1.0f);
    }
}

void Chassis::paint (Graphics& g)
{
    if (! background.isValid()) renderBackground();
    g.drawImage (background, getLocalBounds().toFloat());

    // patch name on a black embossed label strip
    auto r = slotNameBox.toFloat();
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (r.translated (1.5f, 2.5f), 3.0f);
    g.setColour (Colour (0xff1b1b1a));
    g.fillRoundedRectangle (r, 3.0f);
    const int slot = proc.getCurrentProgram();
    String t = proc.isManual() ? String ("MANUAL")
                               : String (slot / 8 + 1) + String (slot % 8 + 1) + "   " + proc.getSlotName (slot).toUpperCase();
    if (proc.isEdited()) t << "  *";
    g.setFont (Font (FontOptions (21.0f, Font::bold)).withExtraKerningFactor (0.12f));
    g.setColour (Colours::white.withAlpha (0.92f));
    g.drawText (t, r.reduced (16, 0), Justification::centredLeft, false);
}

void Chassis::updateLive()
{
    const float pk = jmax (proc.meterL.load(), proc.meterR.load());
    outMeter.setTarget (std::sqrt (jlimit (0.0f, 1.6f, pk) / 1.4125f));
    lfoMeter.setTarget (proc.lfoMeter.load());
    outMeter.tick();
    lfoMeter.tick();
    if (arpLamp != nullptr) arpLamp->setOn (proc.arpLamp.load());

    // memory section
    const int cur = proc.getCurrentProgram();
    if (! writeArmed && selectedSlot() != cur)
    {
        syncing = true;
        bankSel->setValue (cur / VodaProcessor::numPatches, sendNotificationSync);
        patchSel->setValue (cur % VodaProcessor::numPatches, sendNotificationSync);
        syncing = false;
    }
    ++blink;
    const int shown = writeArmed ? selectedSlot() : cur;
    const String digits = (proc.isManual() && ! writeArmed) ? String ("--")
                                                            : String (shown / 8 + 1) + String (shown % 8 + 1);
    display->set (digits, proc.isEdited(), writeArmed ? (blink / 10) % 2 == 0 : true);
    writeBtn->setLit (writeArmed && (blink / 10) % 2 == 0);
    manualBtn->setLit (proc.isManual());
    repaint (slotNameBox.expanded (4));
}

// ===================================================================== Editor
VodaEditor::VodaEditor (VodaProcessor& p)
    : AudioProcessorEditor (&p), chassis (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (chassis);

    const double ratio = (double) Chassis::designW / (double) Chassis::designH;   // 19" x 6U
    setResizable (true, true);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (ratio);
    // free resizing is limited to 50 % .. 150 %; the ZOOM selector snaps to the steps
    setResizeLimits ((int) (baseWidth * 0.5f), (int) (baseWidth * 0.5f / ratio),
                     (int) (baseWidth * 1.5f), (int) (baseWidth * 1.5f / ratio));
    chassis.onZoom = [this] (int i) { applyZoom (i); };
    applyZoom (p.zoomIndex);
    startTimerHz (40);
}

void VodaEditor::applyZoom (int index)
{
    index = jlimit (0, 4, index);
    if (auto* pr = dynamic_cast<VodaProcessor*> (&processor)) pr->zoomIndex = index;
    const double ratio = (double) Chassis::designW / (double) Chassis::designH;
    const int w = roundToInt (baseWidth * zoomLevels[index]);
    setSize (w, roundToInt (w / ratio));
}

VodaEditor::~VodaEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VodaEditor::resized()
{
    const float s = (float) getWidth() / (float) Chassis::designW;
    chassis.setTransform (AffineTransform::scale (s));
    chassis.setBounds (0, 0, Chassis::designW, Chassis::designH);
}

void VodaEditor::timerCallback() { chassis.updateLive(); }
