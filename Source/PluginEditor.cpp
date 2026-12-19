#include "PluginEditor.h"
#include <BinaryData.h>
#include <cmath>

namespace
{
    const juce::Colour backgroundColour(0xff100d10);
    const juce::Colour panelColour(0xff21191e);
    const juce::Colour accentColour(0xff8e3948);
    const juce::Colour textColour(0xffe0d0d3);
    const juce::Colour mutedColour(0xffa77b83);

    juce::Image loadEmbeddedPng(const juce::String& originalFilename)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        {
            if (juce::String(BinaryData::originalFilenames[i]) == originalFilename)
            {
                int dataSize = 0;
                if (const auto* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], dataSize))
                    return juce::ImageCache::getFromMemory(data, dataSize);
            }
        }
        return {};
    }

    float readParameter(const IllnessAudioProcessor& processor, const juce::String& id, float fallback = 0.0f)
    {
        if (const auto* value = processor.parameters.getRawParameterValue(id))
            return value->load(std::memory_order_relaxed);
        return fallback;
    }

    juce::String parameterHelp(const juce::String& id)
    {
        // Short, musician-facing explanations. These are UI-only and do not
        // alter parameter IDs, DSP ranges, automation, or saved project state.
        if (id == "illness_level") return "Main output level of the primary oscillator.";
        if (id == "unison_voices") return "Number of layered oscillator voices. More voices create a thicker sound.";
        if (id == "unison_detune") return "Detunes the unison voices for width and movement.";
        if (id == "waveform") return "Selects the primary oscillator waveform: sine, saw, square, triangle, pulse, organ, or formant.";
        if (id == "waveform2") return "Selects the second oscillator waveform; it also shapes the FM character.";
        if (id == "osc2_level") return "Level of the second oscillator.";
        if (id == "osc_balance") return "Balances the oscillator contribution.";
        if (id == "wave_shaping") return "Bends the oscillator waveform toward a more aggressive shape.";
        if (id == "fm_amount") return "Adds frequency modulation to the oscillator for metallic and complex tones.";
        if (id == "sub_level") return "Adds low-frequency sub-oscillator weight.";
        if (id == "noise_level") return "Adds noise for breath, grit, and texture.";
        if (id == "analog_drift") return "Adds subtle pitch instability for a less static, more organic tone.";
        if (id == "filter_type") return "Choose which frequencies the filter keeps or removes.";
        if (id == "filter_cutoff") return "Sets the filter frequency. Move it down to darken the sound.";
        if (id == "filter_resonance") return "Emphasizes frequencies around the filter cutoff.";
        if (id == "filter_drive") return "Adds saturation in the filter stage.";
        if (id == "filter_env_depth") return "How strongly the filter envelope moves the cutoff.";
        if (id == "filter_fm_amount") return "Amount of frequency modulation applied to the filter.";
        if (id == "filter_fm_rate") return "Speed of the filter frequency modulation.";
        if (id == "filter_mode_blend") return "Blends the available filter responses.";
        if (id == "filter_self_osc") return "Raises resonance toward self-oscillation.";
        if (id == "ring_mod_amount") return "Ring-modulation mix. Creates bell-like, dissonant sidebands.";
        if (id == "ring_mod_frequency") return "Frequency of the ring-modulator oscillator.";
        if (id == "wavefold_amount") return "Folds the waveform to create dense, bright harmonics.";
        if (id == "dissociation_fm") return "Adds a separate FM layer for unstable, complex tones.";
        if (id == "random_pitch_amount") return "Adds controlled random pitch movement.";
        if (id == "nonlinear_drive") return "Pushes the signal into nonlinear distortion.";
        if (id.startsWith("lfo") && id.endsWith("_rate")) return "Sets the modulation speed. Sync can follow musical divisions.";
        if (id.startsWith("lfo") && id.endsWith("_amount")) return "Sets how strongly this LFO modulates its assigned destinations.";
        if (id.startsWith("lfo") && id.endsWith("_randomness")) return "Adds irregular variation to the LFO shape.";
        if (id.startsWith("lfo") && id.endsWith("_waveform")) return "Chooses the repeating modulation shape.";
        if (id.startsWith("lfo") && id.endsWith("_shape")) return "Changes the contour of the LFO waveform.";
        if (id.startsWith("lfo") && id.endsWith("_delay")) return "Wait time before the LFO begins after triggering.";
        if (id.startsWith("lfo") && id.endsWith("_sync")) return "Free runs independently; note divisions set tempo-related speed.";
        if (id.startsWith("lfo") && id.endsWith("_phase")) return "Sets the starting phase of the LFO cycle.";
        if (id.startsWith("matrix") && id.endsWith("_source")) return "Choose what generates the modulation signal for this route.";
        if (id.startsWith("matrix") && id.endsWith("_destination")) return "Choose the parameter controlled by this modulation route.";
        if (id.startsWith("matrix") && id.endsWith("_depth")) return "Bipolar modulation amount: negative and positive values move in opposite directions.";
        if (id.startsWith("amp_")) return "Amplifier envelope: Attack is fade-in, Decay falls to Sustain, Release fades after note-off.";
        if (id.startsWith("filter_") && (id.endsWith("_attack") || id.endsWith("_decay")
            || id.endsWith("_sustain") || id.endsWith("_release")))
            return "Filter envelope timing and level. It shapes how the filter changes over each note.";
        if (id.startsWith("reverb_")) return "Reverb controls the size, decay, tone, pre-delay, and amount of the space effect.";
        if (id.startsWith("delay_")) return "Delay controls echo time, feedback, stereo width, tone, and wet level.";
        if (id.startsWith("distortion_")) return "Distortion controls the clipping character, drive, tone, compression, and mix.";
        if (id.startsWith("chorus_")) return "Chorus adds layered, moving voices for width and thickness.";
        if (id.startsWith("compressor_")) return "Compressor controls dynamic range, response speed, and output compensation.";
        if (id == "final_fx_wet") return "Overall amount of the processed effects signal.";
        if (id == "final_saturation") return "Adds harmonic density to the final output.";
        if (id == "final_soft_clip") return "Softens peaks to reduce harsh clipping.";
        if (id == "master_output") return "Final instrument output level.";
        if (id == "master_limiter") return "Turns the final peak limiter on or off.";
        return "Adjusts this sound-shaping parameter. The numeric field can be edited directly.";
    }

    void drawPreviewFrame(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& heading)
    {
        g.setColour(juce::Colour(0xff171216));
        g.fillRoundedRectangle(area, 9.0f);
        g.setColour(accentColour.withAlpha(0.75f));
        g.drawRoundedRectangle(area, 9.0f, 1.0f);
        g.setColour(mutedColour);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(heading, area.reduced(12.0f).removeFromTop(20.0f), juce::Justification::centredLeft);
    }

    void drawLfoPreview(juce::Graphics& g, juce::Rectangle<float> area,
                        int waveform, float shape, float amount, float randomness,
                        float phaseDegrees, float rateHz, int syncMode,
                        const juce::String& heading)
    {
        drawPreviewFrame(g, area, heading);
        auto graph = area.reduced(16.0f, 34.0f);
        graph.removeFromTop(2.0f);
        graph.removeFromBottom(15.0f);
        const auto midY = graph.getCentreY();
        const auto safeAmount = juce::jlimit(0.0f, 1.0f, amount);
        const auto safeRandomness = juce::jlimit(0.0f, 1.0f, randomness);
        const auto safeShape = juce::jlimit(0.0f, 1.0f, shape);
        const auto phaseOffset = phaseDegrees / 360.0f;
        g.setColour(juce::Colour(0xff59434b));
        g.drawHorizontalLine((int) midY, graph.getX(), graph.getRight());

        juce::Path path;
        for (int i = 0; i <= 160; ++i)
        {
            const auto t = (float) i / 160.0f;
            auto phase = t + phaseOffset;
            phase -= std::floor(phase);
            const auto step = std::floor(phase * 8.0f);
            const auto noise = std::sin(step * 12.9898f + 78.233f) * 43758.5453f;
            const auto randomValue = (noise - std::floor(noise)) * 2.0f - 1.0f;
            float value = 0.0f;
            switch (waveform)
            {
                case 1: value = 1.0f - 4.0f * std::abs(phase - 0.5f); break;
                case 2: value = 2.0f * phase - 1.0f; break;
                case 3: value = phase < 0.5f ? 1.0f : -1.0f; break;
                case 4: value = randomValue; break;
                default: value = std::sin(juce::MathConstants<float>::twoPi * phase); break;
            }
            const auto saturated = std::tanh(value * 9.0f) / std::tanh(9.0f);
            value += (saturated - value) * safeShape;
            value = value * (1.0f - safeRandomness) + randomValue * safeRandomness;
            const auto x = graph.getX() + t * graph.getWidth();
            const auto y = midY - value * graph.getHeight() * 0.42f * safeAmount;
            if (i == 0)
                path.startNewSubPath(x, y);
            else
                path.lineTo(x, y);
        }
        g.setColour(accentColour);
        g.strokePath(path, juce::PathStrokeType(2.0f));
        const juce::StringArray syncNames { "FREE", "1/1", "1/2", "1/4", "1/8", "1/16" };
        const auto safeSync = juce::jlimit(0, syncNames.size() - 1, syncMode);
        g.setColour(mutedColour);
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("DEPTH " + juce::String(safeAmount * 100.0f, 0) + "%   RANDOM "
                       + juce::String(safeRandomness * 100.0f, 0) + "%   "
                       + juce::String(rateHz, 2) + " Hz / " + syncNames[safeSync]
                       + "   •   MODEL PREVIEW",
                   area.reduced(12.0f).removeFromBottom(14.0f), juce::Justification::centredRight);
    }

    void drawEnvelopePreview(juce::Graphics& g, juce::Rectangle<float> area,
                             float attack, float decay, float sustain, float release,
                             float curve, float depth, const juce::String& heading)
    {
        drawPreviewFrame(g, area, heading);
        auto graph = area.reduced(18.0f, 34.0f);
        graph.removeFromBottom(13.0f);
        const auto bottom = graph.getBottom() - 3.0f;
        const auto safeDepth = juce::jlimit(0.0f, 1.0f, depth);
        const auto peak = bottom - (bottom - (graph.getY() + 5.0f)) * safeDepth;
        const auto a = juce::jmax(0.001f, attack);
        const auto d = juce::jmax(0.001f, decay);
        const auto r = juce::jmax(0.001f, release);
        const auto transient = a + d + r;
        const auto transientWidth = graph.getWidth() * 0.66f;
        const auto holdWidth = graph.getWidth() - transientWidth;
        const auto xAttack = graph.getX() + transientWidth * (a / transient);
        const auto xDecay = xAttack + transientWidth * (d / transient);
        const auto xRelease = xDecay + holdWidth;
        const auto sustainLevel = juce::jlimit(0.0f, 1.0f, sustain);
        const auto sustainY = bottom - (bottom - peak) * sustainLevel;
        const auto exponent = std::pow(4.0f, 0.5f - juce::jlimit(0.0f, 1.0f, curve));

        g.setColour(juce::Colour(0xff59434b));
        g.drawHorizontalLine((int) bottom, graph.getX(), graph.getRight());
        juce::Path path;
        path.startNewSubPath(graph.getX(), bottom);
        for (int i = 1; i <= 32; ++i)
        {
            const auto t = (float) i / 32.0f;
            const auto shaped = std::pow(t, exponent);
            path.lineTo(graph.getX() + (xAttack - graph.getX()) * t,
                        bottom + (peak - bottom) * shaped);
        }
        for (int i = 1; i <= 32; ++i)
        {
            const auto t = (float) i / 32.0f;
            const auto shaped = std::pow(t, exponent);
            path.lineTo(xAttack + (xDecay - xAttack) * t,
                        peak + (sustainY - peak) * shaped);
        }
        path.lineTo(xRelease, sustainY);
        for (int i = 1; i <= 32; ++i)
        {
            const auto t = (float) i / 32.0f;
            const auto shaped = std::pow(t, exponent);
            path.lineTo(xRelease + (graph.getRight() - xRelease) * t,
                        sustainY + (bottom - sustainY) * shaped);
        }
        g.setColour(accentColour);
        g.strokePath(path, juce::PathStrokeType(2.0f));
        g.setColour(mutedColour);
        g.setFont(juce::Font(juce::FontOptions(9.0f)));
        g.drawText("DEPTH " + juce::String(safeDepth * 100.0f, 0) + "%   •   MODEL PREVIEW",
                   area.reduced(12.0f).removeFromBottom(13.0f), juce::Justification::centredRight);
    }

    float previewWave(int waveform, float phase, float shape)
    {
        const auto t = phase - std::floor(phase);
        float value = 0.0f;
        switch (waveform)
        {
            case 1: value = 2.0f * t - 1.0f; break;
            case 2: value = t < 0.5f ? 1.0f : -1.0f; break;
            case 3: value = 1.0f - 4.0f * std::abs(t - 0.5f); break;
            default: value = std::sin(juce::MathConstants<float>::twoPi * t); break;
        }
        const auto folded = std::tanh(value * (1.0f + shape * 12.0f));
        return value + (folded - value) * shape;
    }

    void drawOscillatorPreview(juce::Graphics& g, juce::Rectangle<float> area,
                               int waveformA, int waveformB, float shape, float balance,
                               float osc2Level)
    {
        drawPreviewFrame(g, area, "FLESH GENERATOR  /  OSCILLATOR MODEL");
        auto graph = area.reduced(18.0f, 36.0f);
        const auto midY = graph.getCentreY();
        const auto safeShape = juce::jlimit(0.0f, 1.0f, shape);
        const auto safeBalance = juce::jlimit(0.0f, 1.0f, balance);
        const auto safeOsc2 = juce::jlimit(0.0f, 1.0f, osc2Level);
        g.setColour(juce::Colour(0xff59434b));
        g.drawHorizontalLine((int) midY, graph.getX(), graph.getRight());
        for (int osc = 0; osc < 2; ++osc)
        {
            juce::Path path;
            const auto wave = juce::jlimit(0, 3, osc == 0 ? waveformA : waveformB);
            const auto level = osc == 0 ? (1.0f - safeBalance) : safeOsc2 * safeBalance;
            const auto amplitude = 0.82f * level;
            for (int i = 0; i <= 180; ++i)
            {
                const auto t = (float) i / 180.0f;
                const auto value = previewWave(wave, t * 2.0f, safeShape);
                const auto x = graph.getX() + t * graph.getWidth();
                const auto y = midY - value * graph.getHeight() * amplitude;
                if (i == 0) path.startNewSubPath(x, y); else path.lineTo(x, y);
            }
            g.setColour(osc == 0 ? accentColour : mutedColour.withAlpha(0.9f));
            g.strokePath(path, juce::PathStrokeType(osc == 0 ? 2.2f : 1.5f));
        }
        g.setColour(mutedColour);
        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.drawText("OSC 1 / OSC 2  •  MODEL PREVIEW, NOT AN AUDIO METER",
                   graph.removeFromBottom(14.0f).toNearestInt(), juce::Justification::centredRight);
    }

    void drawFilterResponsePreview(juce::Graphics& g, juce::Rectangle<float> area,
                                   int mode, float cutoff, float resonance)
    {
        drawPreviewFrame(g, area, "STRANGULATION  /  FILTER RESPONSE MODEL");
        auto graph = area.reduced(18.0f, 36.0f);
        const auto bottom = graph.getBottom();
        const auto cutoffHz = juce::jlimit(20.0f, 20000.0f, cutoff);
        const auto cutoffX = graph.getX() + graph.getWidth()
            * std::log(cutoffHz / 20.0f) / std::log(1000.0f);
        g.setColour(juce::Colour(0xff59434b));
        for (int i = 1; i < 4; ++i)
            g.drawHorizontalLine(juce::roundToInt(graph.getY() + graph.getHeight() * i / 4.0f),
                                 graph.getX(), graph.getRight());
        g.drawVerticalLine(juce::roundToInt(cutoffX), graph.getY(), bottom);
        juce::Path response;
        for (int i = 0; i <= 180; ++i)
        {
            const auto t = (float) i / 180.0f;
            const auto hz = 20.0f * std::pow(1000.0f, t);
            const auto ratio = hz / cutoffHz;
            const auto peak = std::exp(-std::pow(std::log(juce::jmax(0.001f, ratio)), 2.0f) * 7.0f)
                              * juce::jlimit(0.0f, 1.0f, resonance) * 0.75f;
            float gain = 0.0f;
            switch (mode)
            {
                case 1: gain = ratio * ratio / (1.0f + ratio * ratio); break;
                case 2: gain = std::exp(-std::pow(std::log(juce::jmax(0.001f, ratio)), 2.0f) * 5.0f); break;
                case 3: gain = 1.0f - std::exp(-std::pow(std::log(juce::jmax(0.001f, ratio)), 2.0f) * 5.0f); break;
                default: gain = 1.0f / std::sqrt(1.0f + std::pow(ratio, 4.0f)); break;
            }
            gain = juce::jlimit(0.0f, 1.0f, gain + peak);
            const auto x = graph.getX() + t * graph.getWidth();
            const auto y = bottom - gain * graph.getHeight();
            if (i == 0) response.startNewSubPath(x, y); else response.lineTo(x, y);
        }
        g.setColour(accentColour);
        g.strokePath(response, juce::PathStrokeType(2.2f));
        g.setColour(mutedColour);
        g.setFont(juce::Font(juce::FontOptions(10.0f)));
        g.drawText(juce::String(cutoffHz, 0) + " Hz  /  RES " + juce::String(resonance * 100.0f, 0) + "%",
                   graph.removeFromBottom(14.0f).toNearestInt(), juce::Justification::centredRight);
    }

    void drawMatrixOverview(juce::Graphics& g, juce::Rectangle<float> area,
                            const IllnessAudioProcessor& processor)
    {
        drawPreviewFrame(g, area, "MATRIX  /  EIGHT ROUTING SLOTS");
        auto inner = area.reduced(14.0f, 30.0f);
        const auto columnGap = 18.0f;
        const auto rowGap = 4.0f;
        const auto columnWidth = (inner.getWidth() - columnGap) * 0.5f;
        const auto rowHeight = (inner.getHeight() - rowGap * 3.0f) * 0.25f;
        const juce::StringArray sourceNames { "Off", "LFO 1", "LFO 2", "AMP ENV", "FILTER ENV", "PARANOIA", "INSTABILITY" };
        const juce::StringArray targetNames { "Off", "GAS / Cutoff", "HALLUCINATION / Resonance",
            "SUFFOCATION / Filter Drive", "CHOKING / Filter Env", "PRESSURE / Filter FM",
            "OBSTRUCTION / Mode Blend", "AGGRESSION / Self Osc", "REPETITION / Delay Feedback",
            "HAUNTED / Delay Wet", "BRUTALITY / Distortion Drive", "CONTAMINATION / Distortion Wet",
            "FLESH / Pitch", "POSSESSION / Osc Balance", "MALFORMATION / Wave Shape", "MUTILATION / Oscillator FM",
            "MADNESS / Ring Mod", "DISTORTED REALITY / Wavefold", "PARANOIA / Random Pitch",
            "DEGENERATION / Nonlinear Drive", "DISSOCIATION / FM" };

        for (int slot = 0; slot < 8; ++slot)
        {
            const auto column = slot / 4;
            const auto row = slot % 4;
            const auto x = inner.getX() + (float) column * (columnWidth + columnGap);
            const auto y = inner.getY() + (float) row * (rowHeight + rowGap);
            const auto source = juce::jlimit(0, sourceNames.size() - 1,
                juce::roundToInt(readParameter(processor, "matrix" + juce::String(slot + 1) + "_source")));
            const auto target = juce::jlimit(0, targetNames.size() - 1,
                juce::roundToInt(readParameter(processor, "matrix" + juce::String(slot + 1) + "_destination")));
            const auto depth = juce::jlimit(-1.0f, 1.0f,
                readParameter(processor, "matrix" + juce::String(slot + 1) + "_depth"));

            g.setColour(panelColour.brighter(0.18f));
            g.fillRoundedRectangle(x, y, columnWidth, rowHeight, 3.0f);
            g.setColour(mutedColour);
            g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
            g.drawText("R" + juce::String(slot + 1), (int) x + 5, (int) y,
                       24, (int) rowHeight, juce::Justification::centredLeft);

            const auto barX = x + 32.0f;
            const auto barW = juce::jmin(76.0f, columnWidth * 0.19f);
            const auto barY = y + rowHeight * 0.39f;
            const auto barH = juce::jmax(3.0f, rowHeight * 0.22f);
            const auto mid = barX + barW * 0.5f;
            g.setColour(panelColour.brighter(0.55f));
            g.fillRoundedRectangle(barX, barY, barW, barH, 2.0f);
            g.setColour(accentColour);
            g.fillRoundedRectangle(depth >= 0.0f ? mid : mid + depth * barW * 0.5f,
                                   barY, std::abs(depth) * barW * 0.5f, barH, 2.0f);

            const auto depthWidth = 48;
            const auto textX = barX + barW + 8.0f;
            const auto textWidth = juce::jmax(30.0f, x + columnWidth - textX - (float) depthWidth - 8.0f);
            const auto routeName = source == 0 || target == 0 ? "OFF" :
                (sourceNames[source] + " > " + targetNames[target]);
            const auto depthLabel = (depth > 0.0f ? "+" : "")
                + juce::String(depth * 100.0f, 0) + "%";
            g.setColour(textColour);
            g.setFont(juce::Font(juce::FontOptions(10.0f)));
            g.drawFittedText(routeName,
                juce::Rectangle<int>((int) textX, (int) y, (int) textWidth, (int) rowHeight),
                juce::Justification::centredLeft, 1);
            g.setColour(mutedColour);
            g.drawText(depthLabel,
                juce::Rectangle<int>((int) (x + columnWidth - (float) depthWidth - 5.0f),
                                     (int) y, depthWidth, (int) rowHeight),
                juce::Justification::centredRight);
        }
    }
    void drawFxOverview(juce::Graphics& g, juce::Rectangle<float> area,
                        const IllnessAudioProcessor& processor)
    {
        drawPreviewFrame(g, area, "AFTERMATH  /  EFFECT SIGNAL PATH");
        const juce::StringArray names { "REVERB", "DELAY", "DISTORTION", "CHORUS", "COMPRESSOR" };
        const juce::StringArray ids { "reverb_wet", "delay_wet", "distortion_wet", "chorus_wet", "compressor_threshold" };
        auto inner = area.reduced(16.0f, 34.0f);
        const auto gap = 8.0f;
        const auto blockW = (inner.getWidth() - gap * 4.0f) / 5.0f;
        for (int i = 0; i < names.size(); ++i)
        {
            const auto x = inner.getX() + i * (blockW + gap);
            g.setColour(panelColour.brighter(0.25f));
            g.fillRoundedRectangle(x, inner.getY() + 4.0f, blockW, inner.getHeight() - 8.0f, 5.0f);
            g.setColour(accentColour.withAlpha(0.8f));
            g.drawRoundedRectangle(x, inner.getY() + 4.0f, blockW, inner.getHeight() - 8.0f, 5.0f, 1.0f);
            const auto rawValue = readParameter(processor, ids[i]);
            // Wet controls are already normalized. Compressor threshold is -60..0 dB,
            // so convert it to a 0..1 activity-position display instead of treating
            // the makeup gain (0..24 dB) as a wet amount.
            const auto value = i == 4
                ? juce::jlimit(0.0f, 1.0f, (rawValue + 60.0f) / 60.0f)
                : juce::jlimit(0.0f, 1.0f, rawValue);
            g.setColour(accentColour);
            g.fillRoundedRectangle(x + 7.0f, inner.getBottom() - 18.0f - value * (inner.getHeight() - 34.0f),
                                   blockW - 14.0f, 5.0f + value * (inner.getHeight() - 34.0f), 2.0f);
            g.setColour(textColour);
            g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
            g.drawFittedText(names[i], juce::Rectangle<int>((int) x + 3, (int) inner.getY() + 8,
                              (int) blockW - 6, 24), juce::Justification::centred, 1);
        }
    }

    void drawPsychoOverview(juce::Graphics& g, juce::Rectangle<float> area,
                            const IllnessAudioProcessor& processor)
    {
        drawPreviewFrame(g, area, "PSYCHOSIS ENGINE  /  NONLINEAR MODULATION");
        const juce::StringArray names { "RING MOD", "WAVEFOLD", "FM", "RANDOM PITCH", "NONLINEAR" };
        const juce::StringArray ids { "ring_mod_amount", "wavefold_amount", "dissociation_fm",
                                      "random_pitch_amount", "nonlinear_drive" };
        const float maxima[] { 1.0f, 1.0f, 1.0f, 24.0f, 1.0f };
        auto inner = area.reduced(16.0f, 34.0f);
        const auto gap = 8.0f;
        const auto blockW = (inner.getWidth() - gap * 4.0f) / 5.0f;
        for (int i = 0; i < names.size(); ++i)
        {
            const auto x = inner.getX() + i * (blockW + gap);
            const auto raw = readParameter(processor, ids[i]);
            const auto normalized = juce::jlimit(0.0f, 1.0f, raw / maxima[i]);
            g.setColour(panelColour.brighter(0.25f));
            g.fillRoundedRectangle(x, inner.getY() + 4.0f, blockW, inner.getHeight() - 8.0f, 5.0f);
            g.setColour(accentColour.withAlpha(0.8f));
            g.drawRoundedRectangle(x, inner.getY() + 4.0f, blockW, inner.getHeight() - 8.0f, 5.0f, 1.0f);
            g.setColour(accentColour);
            g.fillRoundedRectangle(x + 7.0f, inner.getBottom() - 18.0f - normalized * (inner.getHeight() - 34.0f),
                                   blockW - 14.0f, 5.0f + normalized * (inner.getHeight() - 34.0f), 2.0f);
            g.setColour(textColour);
            g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
            g.drawFittedText(names[i], juce::Rectangle<int>((int) x + 3, (int) inner.getY() + 8,
                              (int) blockW - 6, 24), juce::Justification::centred, 1);
            g.setColour(mutedColour);
            g.setFont(juce::Font(juce::FontOptions(9.0f)));
            g.drawText(juce::String(raw, 2),
                       juce::Rectangle<int>((int) x + 3, (int) inner.getBottom() - 18,
                                            (int) blockW - 6, 14), juce::Justification::centred);
        }
    }

    void drawFinalDecayOverview(juce::Graphics& g, juce::Rectangle<float> area,
                                const IllnessAudioProcessor& processor)
    {
        drawPreviewFrame(g, area, "FINAL DECAY  /  MASTER OUTPUT STAGE");
        const juce::StringArray names { "VOID / WET", "SATURATION", "SOFT CLIP", "OUTPUT", "LIMITER" };
        const juce::StringArray ids { "final_fx_wet", "final_saturation", "final_soft_clip",
                                      "master_output", "master_limiter" };
        auto inner = area.reduced(16.0f, 34.0f);
        const auto gap = 8.0f;
        const auto blockW = (inner.getWidth() - gap * 4.0f) / 5.0f;
        for (int i = 0; i < names.size(); ++i)
        {
            const auto x = inner.getX() + i * (blockW + gap);
            const auto raw = readParameter(processor, ids[i]);
            const auto normalized = i == 3 ? juce::jlimit(0.0f, 1.0f, raw / 2.0f)
                                  : juce::jlimit(0.0f, 1.0f, raw);
            g.setColour(panelColour.brighter(0.25f));
            g.fillRoundedRectangle(x, inner.getY() + 4.0f, blockW, inner.getHeight() - 8.0f, 5.0f);
            g.setColour(accentColour.withAlpha(0.8f));
            g.drawRoundedRectangle(x, inner.getY() + 4.0f, blockW, inner.getHeight() - 8.0f, 5.0f, 1.0f);
            g.setColour(accentColour);
            g.fillRoundedRectangle(x + 7.0f, inner.getBottom() - 18.0f - normalized * (inner.getHeight() - 34.0f),
                                   blockW - 14.0f, 5.0f + normalized * (inner.getHeight() - 34.0f), 2.0f);
            g.setColour(textColour);
            g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
            g.drawFittedText(names[i], juce::Rectangle<int>((int) x + 3, (int) inner.getY() + 8,
                              (int) blockW - 6, 24), juce::Justification::centred, 1);
            g.setColour(mutedColour);
            g.setFont(juce::Font(juce::FontOptions(9.0f)));
            const auto display = i == 4 ? juce::String(raw >= 0.5f ? "ON" : "OFF") : juce::String(raw, 2);
            g.drawText(display, juce::Rectangle<int>((int) x + 3, (int) inner.getBottom() - 18,
                                                      (int) blockW - 6, 14), juce::Justification::centred);
        }
    }
}

void IllnessKnobLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                                   float sliderPosProportional, float rotaryStartAngle,
                                                   float rotaryEndAngle, juce::Slider& slider)
{
    if (knobImage.isNull())
    {
        juce::LookAndFeel_V4::drawRotarySlider(g, x, y, width, height, sliderPosProportional,
                                               rotaryStartAngle, rotaryEndAngle, slider);
        return;
    }

    const auto diameter = (float) juce::jmax(1, juce::jmin(width, height) - 12);
    const auto cx = (float) x + (float) width * 0.5f;
    const auto cy = (float) y + (float) height * 0.5f;
    const auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const auto imageArea = juce::Rectangle<float>(-diameter * 0.5f, -diameter * 0.5f, diameter, diameter);
    g.saveState();
    g.addTransform(juce::AffineTransform::rotation(angle, cx, cy));
    g.drawImageWithin(knobImage, juce::roundToInt(cx - diameter * 0.5f),
                      juce::roundToInt(cy - diameter * 0.5f),
                      juce::roundToInt(diameter), juce::roundToInt(diameter),
                      juce::RectanglePlacement::centred);
    g.restoreState();
}

IllnessAudioProcessorEditor::IllnessAudioProcessorEditor(IllnessAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p),
      chassisImage(loadEmbeddedPng("Корпус.png")),
      knobLookAndFeel(loadEmbeddedPng("Крутилка.png"))
{
    // Restore the last editor geometry and selected page from the plugin state.
    // Values are clamped so malformed/old host state cannot create an unusable window.
    const auto savedWidth = (int) audioProcessor.parameters.state.getProperty("illnessEditorWidth", 1160);
    const auto savedPage = (int) audioProcessor.parameters.state.getProperty("illnessEditorPage", 0);
    // Keep one fixed aspect ratio. Width is the persisted scale source; height
    // is derived so malformed/older state cannot stretch the interface.
    const auto restoredWidth = juce::jlimit(812, 2320, savedWidth);
    const auto restoredHeight = juce::roundToInt((double) restoredWidth * 900.0 / 1160.0);
    setSize(restoredWidth, restoredHeight);
    setResizable(true, true);
    setResizeLimits(812, 630, 2320, 1800);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(1160.0 / 900.0);
    startTimerHz(30);

    addSlider("FLESH", "illness_level", "ILLNESS");
    addSlider("FLESH", "unison_voices", "MOANS");
    addSlider("FLESH", "unison_detune", "TEARFULNESS");
    addChoice("FLESH", "waveform", "NIGHTMARE", { "Sine", "Saw", "Square", "Triangle", "Pulse", "Organ", "Formant" });
    addChoice("FLESH", "waveform2", "SECOND FLESH", { "Sine", "Saw", "Square", "Triangle", "Pulse", "Organ", "Formant" });
    addSlider("FLESH", "osc2_level", "SECOND OSCILLATOR");
    addSlider("FLESH", "osc_balance", "POSSESSION");
    addSlider("FLESH", "wave_shaping", "MALFORMATION");
    addSlider("FLESH", "fm_amount", "MUTILATION");
    addSlider("FLESH", "sub_level", "PARASITE");
    addSlider("FLESH", "noise_level", "ABYSS");
    addSlider("FLESH", "analog_drift", "INSTABILITY");

    addChoice("FILTER", "filter_type", "STRANGULATION", { "Low-pass", "High-pass", "Band-pass", "Notch" });
    addSlider("FILTER", "filter_cutoff", "GAS");
    addSlider("FILTER", "filter_resonance", "HALLUCINATION");
    addSlider("FILTER", "filter_drive", "SUFFOCATION");
    addSlider("FILTER", "filter_env_depth", "CHOKING");
    addSlider("FILTER", "filter_fm_amount", "PRESSURE");
    addSlider("FILTER", "filter_fm_rate", "FILTER FM RATE");
    addSlider("FILTER", "filter_mode_blend", "OBSTRUCTION");
    addSlider("FILTER", "filter_self_osc", "AGGRESSION");

    addSlider("MOD", "ring_mod_amount", "MADNESS");
    addSlider("MOD", "ring_mod_frequency", "DELIRIUM");
    addSlider("MOD", "wavefold_amount", "DISTORTED REALITY");
    addSlider("MOD", "dissociation_fm", "DISSOCIATION");
    addSlider("MOD", "random_pitch_amount", "PARANOIA");
    addSlider("MOD", "nonlinear_drive", "DEGENERATION");

    for (int n = 1; n <= 2; ++n)
    {
        const auto suffix = juce::String(n);
        addSlider("LFO", "lfo" + suffix + "_rate", "TREMORS " + suffix);
        addSlider("LFO", "lfo" + suffix + "_amount", "AGONY " + suffix);
        addSlider("LFO", "lfo" + suffix + "_randomness", "SEIZURE " + suffix);
        addChoice("LFO", "lfo" + suffix + "_waveform", "CONVULSION " + suffix,
                  { "Sine", "Triangle", "Saw", "Square", "Sample & Hold" });
        addSlider("LFO", "lfo" + suffix + "_shape", "SPASM " + suffix);
        addSlider("LFO", "lfo" + suffix + "_delay", "RELAPSE " + suffix);
        addChoice("LFO", "lfo" + suffix + "_sync", "CONTAGION " + suffix,
                  { "Free", "1/1", "1/2", "1/4", "1/8", "1/16" });
        addSlider("LFO", "lfo" + suffix + "_phase", "DISORDER " + suffix);
    }

    addSlider("ENV", "amp_attack", "PANIC");
    addSlider("ENV", "amp_decay", "DECAY OF FLESH");
    addSlider("ENV", "amp_sustain", "DESPAIR");
    addSlider("ENV", "amp_release", "DEATH WISH");
    addSlider("ENV", "trauma_curve", "TRAUMA");
    addSlider("ENV", "filter_attack", "FILTER PANIC");
    addSlider("ENV", "filter_decay", "FILTER DECAY");
    addSlider("ENV", "filter_sustain", "FILTER SUSTAIN");
    addSlider("ENV", "filter_release", "FILTER RELEASE");
    addSlider("ENV", "filter_env_depth", "SUFFERING");

    const juce::StringArray matrixSources { "Off", "LFO 1", "LFO 2", "AMP ENV", "FILTER ENV", "PARANOIA", "INSTABILITY" };
    const juce::StringArray matrixDestinations { "Off", "GAS / Cutoff", "HALLUCINATION / Resonance",
        "SUFFOCATION / Filter Drive", "CHOKING / Filter Env", "PRESSURE / Filter FM",
        "OBSTRUCTION / Mode Blend", "AGGRESSION / Self Osc", "REPETITION / Delay Feedback",
        "HAUNTED / Delay Wet", "BRUTALITY / Distortion Drive", "CONTAMINATION / Distortion Wet",
        "FLESH / Pitch (±24 semitones)", "POSSESSION / Osc Balance",
        "MALFORMATION / Wave Shape", "MUTILATION / Oscillator FM",
        "MADNESS / Ring Mod", "DISTORTED REALITY / Wavefold", "PARANOIA / Random Pitch",
        "DEGENERATION / Nonlinear Drive", "DISSOCIATION / FM" };
    for (int slot = 1; slot <= 8; ++slot)
    {
        const auto suffix = juce::String(slot);
        addChoice("MATRIX", "matrix" + suffix + "_source", "ROUTE " + suffix + " SOURCE", matrixSources);
        addChoice("MATRIX", "matrix" + suffix + "_destination", "ROUTE " + suffix + " TARGET", matrixDestinations);
        addSlider("MATRIX", "matrix" + suffix + "_depth", "ROUTE " + suffix + " DEPTH");
    }

    addSlider("AFTERMATH", "reverb_room_size", "HAUNTING");
    addSlider("AFTERMATH", "reverb_decay", "ETERNITY");
    addSlider("AFTERMATH", "reverb_damping", "COLDNESS");
    addSlider("AFTERMATH", "reverb_predelay", "DISTANCE");
    addSlider("AFTERMATH", "reverb_wet", "GHOSTS");
    addSlider("AFTERMATH", "delay_feedback", "REPETITION");
    addSlider("AFTERMATH", "delay_time", "AFTERLIFE");
    addSlider("AFTERMATH", "delay_width", "CONFUSION");
    addSlider("AFTERMATH", "delay_tone", "DECAYING");
    addSlider("AFTERMATH", "delay_wet", "HAUNTED");
    addSlider("AFTERMATH", "distortion_drive", "BRUTALITY");
    addChoice("AFTERMATH", "distortion_type", "DESTRUCTION",
              { "Soft Clip", "Hard Clip", "Fold", "Asymmetric" });
    addSlider("AFTERMATH", "distortion_tone", "ROTTEN");
    addSlider("AFTERMATH", "distortion_compression", "COLLAPSE");
    addSlider("AFTERMATH", "distortion_wet", "CONTAMINATION");
    addSlider("AFTERMATH", "chorus_depth", "MUTATION");
    addSlider("AFTERMATH", "chorus_rate", "SHIVER");
    addSlider("AFTERMATH", "chorus_voices", "MULTIPLICATION");
    addSlider("AFTERMATH", "chorus_width", "DISPLACEMENT");
    addSlider("AFTERMATH", "chorus_wet", "DISTORTION OF SELF");
    addSlider("AFTERMATH", "compressor_threshold", "CRUSH");
    addSlider("AFTERMATH", "compressor_ratio", "SUFFOCATION");
    addSlider("AFTERMATH", "compressor_attack", "COLLAPSED");
    addSlider("AFTERMATH", "compressor_release", "RECOVERY");
    addSlider("AFTERMATH", "compressor_makeup", "PULSE");

    addSlider("FINAL DECAY", "final_fx_wet", "VOID");
    addSlider("FINAL DECAY", "final_saturation", "DREADFULNESS");
    addSlider("FINAL DECAY", "final_soft_clip", "COLLAPSE");
    addSlider("FINAL DECAY", "master_output", "DEVOUR");
    addSlider("FINAL DECAY", "master_limiter", "DEATH");

        const juce::StringArray pageTips {
            "Oscillators, unison, waveform, sub, noise, and pitch character.",
            "Filter type, cutoff, resonance, drive, and filter modulation.",
            "Experimental tone destruction: ring modulation, wavefold, FM, and random pitch.",
            "Two independent low-frequency modulation generators.",
            "Amplitude and filter envelopes: how each note evolves over time.",
            "Reverb, delay, distortion, chorus, and compression.",
            "Final effects blend, saturation, soft clipping, output, and limiter.",
            "Connect modulation sources to destinations with bipolar depth."
        };
    for (int i = 0; i < pageNames.size(); ++i)
    {
        auto button = std::make_unique<juce::TextButton>(pageNames[i]);
        button->setTooltip(pageTips[i]);
        button->setClickingTogglesState(true);
        button->setRadioGroupId(9001);
        button->setColour(juce::TextButton::buttonColourId, panelColour);
        button->setColour(juce::TextButton::buttonOnColourId, accentColour);
        button->setColour(juce::TextButton::textColourOffId, mutedColour);
        button->setColour(juce::TextButton::textColourOnId, textColour);
        button->onClick = [this, i] { selectPage(i); };
        addAndMakeVisible(*button);
        pageButtons.push_back(std::move(button));
    }
    pageButtons.front()->setToggleState(true, juce::dontSendNotification);
    selectPage(juce::jlimit(0, pageNames.size() - 1, savedPage));
}

void IllnessAudioProcessorEditor::addSlider(const juce::String& page, const juce::String& id,
                                             const juce::String& title)
{
    auto control = std::make_unique<Control>();
    control->page = page;
    control->parameterID = id;
    control->title = title;
    control->label.setText(title, juce::dontSendNotification);
    control->label.setJustificationType(juce::Justification::centred);
    control->label.setColour(juce::Label::textColourId, textColour);
    control->label.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    control->label.setTooltip(parameterHelp(id));
    control->slider.setTooltip(parameterHelp(id));
    control->slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    control->slider.setLookAndFeel(&knobLookAndFeel);
    // A bounded 270-degree sweep: left stop is minimum, right stop is maximum.
    // The control remains continuous; there are no detents or quantized steps.
    control->slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                        juce::MathConstants<float>::pi * 2.75f, true);
    control->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 82, 20);
    control->slider.setColour(juce::Slider::rotarySliderFillColourId, accentColour);
    control->slider.setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff49343b));
    control->slider.setColour(juce::Slider::thumbColourId, textColour);
    control->slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    control->slider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    control->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, id, control->slider);

    // Keep the plugin's own value box explicit about units. The attachment's
    // callbacks are replaced only for display/parsing; the attached raw value
    // and APVTS automation remain unchanged.
    juce::String suffix;
    int decimals = 2;
    if (id == "filter_cutoff")
    {
        suffix = " Hz";
        decimals = 0;
    }
    else if (id == "ring_mod_frequency")
    {
        // Preserve the low end of the 0.1–2000 Hz carrier range in the display.
        suffix = " Hz";
        decimals = 1;
    }
    else if (id == "filter_fm_rate" || id == "chorus_rate"
             || id == "lfo1_rate" || id == "lfo2_rate")
    {
        // These ranges extend below 0.1 Hz; retain hundredths so the minimum
        // values never appear as 0.0 Hz in the editor.
        suffix = " Hz";
        decimals = 2;
    }
    else if (id == "amp_attack" || id == "amp_decay" || id == "amp_release"
             || id == "filter_attack" || id == "filter_decay" || id == "filter_release")
    {
        suffix = " s";
        decimals = 3;
    }
    else if (id == "lfo1_delay" || id == "lfo2_delay")
        suffix = " s";
    else if (id == "reverb_predelay" || id == "delay_time"
             || id == "compressor_attack" || id == "compressor_release")
    {
        suffix = " ms";
        // Compressor attack reaches 0.1 ms; one decimal preserves that range.
        decimals = id == "compressor_attack" ? 1 : 0;
    }
    else if (id == "unison_detune")
    {
        suffix = " cents";
        decimals = 1;
    }
    else if (id == "unison_voices" || id == "chorus_voices")
    {
        suffix = " voices";
        decimals = 0;
    }
    else if (id == "lfo1_phase" || id == "lfo2_phase")
    {
        suffix = " deg";
        decimals = 0;
    }
    else if (id == "compressor_threshold" || id == "compressor_makeup")
        suffix = " dB";
    else if (id == "compressor_ratio")
    {
        suffix = ":1";
        decimals = 1;
    }
    else if (id == "illness_level" || id == "osc2_level" || id == "osc_balance"
             || id == "wave_shaping" || id == "fm_amount" || id == "sub_level"
             || id == "noise_level" || id == "analog_drift" || id == "filter_resonance"
             || id == "filter_drive" || id == "filter_env_depth" || id == "filter_fm_amount"
             || id == "filter_mode_blend" || id == "filter_self_osc" || id == "amp_sustain"
             || id == "trauma_curve" || id == "ring_mod_amount" || id == "wavefold_amount"
             || id == "random_pitch_amount" || id == "nonlinear_drive" || id == "dissociation_fm"
             || id == "reverb_room_size" || id == "reverb_decay"
             || id == "reverb_damping" || id == "reverb_wet" || id == "delay_feedback" || id == "delay_width" || id == "delay_tone"
             || id == "delay_wet" || id == "distortion_drive" || id == "distortion_tone"
             || id == "distortion_compression" || id == "distortion_wet" || id == "chorus_depth"
             || id == "chorus_width" || id == "chorus_wet" || id == "filter_sustain"
             || id == "final_fx_wet" || id == "final_saturation" || id == "final_soft_clip"
             || id == "master_output"
             || id == "lfo1_amount" || id == "lfo1_randomness" || id == "lfo1_shape"
             || id == "lfo2_amount" || id == "lfo2_randomness" || id == "lfo2_shape"
             || (id.startsWith("matrix") && id.endsWith("_depth")))
    {
        suffix = "%";
        decimals = 0;
    }

    control->slider.textFromValueFunction = [suffix, decimals](double value)
    {
        return juce::String(value, decimals) + suffix;
    };
    control->slider.valueFromTextFunction = [suffix](const juce::String& text)
    {
        // Accept both decimal conventions (e.g. 1.25 and 1,25) while still
        // allowing the displayed unit suffix to be ignored by JUCE parsing.
        const auto normalizedText = text.trim().replace(",", ".");
        const auto parsed = normalizedText.getDoubleValue();
        return suffix == "%" ? parsed * 0.01 : parsed;
    };
    if (id == "master_limiter")
    {
        control->slider.textFromValueFunction = [](double value)
        {
            return value >= 0.5 ? juce::String("ON") : juce::String("OFF");
        };
        control->slider.valueFromTextFunction = [](const juce::String& text)
        {
            const auto value = text.trim().toUpperCase();
            if (value == "ON") return 1.0;
            if (value == "OFF") return 0.0;
            return text.getDoubleValue();
        };
    }
    addAndMakeVisible(control->label);
    addAndMakeVisible(control->slider);
    controls.push_back(std::move(control));
}

void IllnessAudioProcessorEditor::addChoice(const juce::String& page, const juce::String& id,
                                              const juce::String& title, const juce::StringArray& choices)
{
    auto control = std::make_unique<Control>();
    control->page = page;
    control->parameterID = id;
    control->title = title;
    control->isChoice = true;
    control->label.setText(title, juce::dontSendNotification);
    control->label.setJustificationType(juce::Justification::centred);
    control->label.setColour(juce::Label::textColourId, textColour);
    control->label.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    control->label.setTooltip(parameterHelp(id));
    control->combo.setTooltip(parameterHelp(id));
    for (int i = 0; i < choices.size(); ++i)
        control->combo.addItem(choices[i], i + 1);
    control->combo.setColour(juce::ComboBox::backgroundColourId, panelColour);
    control->combo.setColour(juce::ComboBox::textColourId, textColour);
    control->combo.setColour(juce::ComboBox::outlineColourId, accentColour);
    control->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, id, control->combo);
    addAndMakeVisible(control->label);
    addAndMakeVisible(control->combo);
    controls.push_back(std::move(control));
}

void IllnessAudioProcessorEditor::selectPage(int pageIndex)
{
    activePage = juce::jlimit(0, pageNames.size() - 1, pageIndex);
    audioProcessor.parameters.state.setProperty("illnessEditorPage", activePage, nullptr);
    for (int i = 0; i < (int) pageButtons.size(); ++i)
        pageButtons[(size_t) i]->setToggleState(i == activePage, juce::dontSendNotification);
    updatePageVisibility();
    resized();
    repaint();
}

void IllnessAudioProcessorEditor::updatePageVisibility()
{
    const auto selectedPage = pageNames[activePage];
    for (auto& control : controls)
    {
        const bool visible = control->page == selectedPage;
        control->label.setVisible(visible);
        if (control->isChoice)
            control->combo.setVisible(visible);
        else
            control->slider.setVisible(visible);
    }
}

void IllnessAudioProcessorEditor::paint(juce::Graphics& g)
{
    const auto uiScale = juce::jlimit(0.7f, 2.0f,
        juce::jmin((float) getWidth() / 1160.0f, (float) getHeight() / 900.0f));
    g.addTransform(juce::AffineTransform::scale(uiScale));
    constexpr float designWidth = 1160.0f;
    constexpr float designHeight = 900.0f;
    g.fillAll(backgroundColour);
    // Keep the supplied 16:9 chassis artwork proportional; never stretch it.
    if (chassisImage.isValid())
        g.drawImageWithin(chassisImage, 0, 0, (int) designWidth, (int) designHeight,
                          juce::RectanglePlacement::centred);
    g.setColour(accentColour);
    g.drawRoundedRectangle(juce::Rectangle<float>(0.0f, 0.0f, designWidth, designHeight).reduced(10.0f), 16.0f, 2.0f);

    g.setColour(textColour);
    g.setFont(juce::Font(juce::FontOptions(34.0f, juce::Font::bold)));
    g.drawText("ILLNESS", 28, 18, (int) designWidth - 56, 46, juce::Justification::centredLeft);
    g.setColour(mutedColour);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawText("BIO-HORROR SYNTHESIZER  /  ANALOG ORGANIC ENGINE",
               30, 65, (int) designWidth - 60, 22, juce::Justification::centredLeft);

    g.setColour(panelColour.withAlpha(chassisImage.isValid() ? 0.28f : 1.0f));
    g.fillRoundedRectangle(juce::Rectangle<float>(22.0f, 132.0f,
                              designWidth - 44.0f, designHeight - 154.0f), 12.0f);
    g.setColour(accentColour.withAlpha(0.65f));
    g.drawRoundedRectangle(juce::Rectangle<float>(22.0f, 132.0f,
                              designWidth - 44.0f, designHeight - 154.0f), 12.0f, 1.0f);
    g.setColour(textColour);
    g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
    g.drawText(pageNames[activePage], 42, 145, (int) designWidth - 84, 26, juce::Justification::centredLeft);

    const int left = 40;
    const int top = 184;
    const int areaW = 1160 - 80;
    const int areaH = 900 - 224;
    const int cellH = areaH / 6;
    if (pageNames[activePage] == "LFO")
    {
        const auto cardY = (float) (top + cellH * 4 + 8);
        const auto cardH = designHeight - cardY - 30.0f;
        const auto cardW = ((float) areaW - 16.0f) * 0.5f;
        for (int lfo = 1; lfo <= 2; ++lfo)
        {
            const auto suffix = juce::String(lfo);
            const auto x = (float) left + (float) (lfo - 1) * (cardW + 16.0f);
            const auto waveform = juce::roundToInt(readParameter(audioProcessor, "lfo" + suffix + "_waveform"));
            const auto shape = readParameter(audioProcessor, "lfo" + suffix + "_shape");
            const auto amount = readParameter(audioProcessor, "lfo" + suffix + "_amount");
            const auto randomness = readParameter(audioProcessor, "lfo" + suffix + "_randomness");
            const auto phase = readParameter(audioProcessor, "lfo" + suffix + "_phase");
            const auto rate = readParameter(audioProcessor, "lfo" + suffix + "_rate");
            const auto sync = juce::roundToInt(readParameter(audioProcessor, "lfo" + suffix + "_sync"));
            drawLfoPreview(g, { x, cardY, cardW, cardH }, waveform, shape, amount,
                randomness, phase, rate, sync, "NERVOUS SYSTEM  /  LFO " + suffix);
        }
    }
    else if (pageNames[activePage] == "ENV")
    {
        const auto cardY = (float) (top + cellH * 2 + 12);
        const auto cardH = designHeight - cardY - 30.0f;
        const auto cardW = ((float) areaW - 16.0f) * 0.5f;
        drawEnvelopePreview(g, { (float) left, cardY, cardW, cardH },
            readParameter(audioProcessor, "amp_attack", 0.01f),
            readParameter(audioProcessor, "amp_decay", 0.4f),
            readParameter(audioProcessor, "amp_sustain", 0.7f),
            readParameter(audioProcessor, "amp_release", 0.6f),
            readParameter(audioProcessor, "trauma_curve", 0.5f), 1.0f, "ORGANIC RESPONSE  /  AMP ENV");
        drawEnvelopePreview(g, { (float) left + cardW + 16.0f, cardY, cardW, cardH },
            readParameter(audioProcessor, "filter_attack", 0.02f),
            readParameter(audioProcessor, "filter_decay", 0.5f),
            readParameter(audioProcessor, "filter_sustain", 0.0f),
            readParameter(audioProcessor, "filter_release", 0.4f),
            readParameter(audioProcessor, "trauma_curve", 0.5f),
            readParameter(audioProcessor, "filter_env_depth"), "STRANGULATION  /  FILTER ENV");
    }
    else if (pageNames[activePage] == "FLESH")
    {
        const auto cardY = (float) (top + cellH * 3 + 8);
        const auto cardH = designHeight - cardY - 30.0f;
        drawOscillatorPreview(g, { (float) left, cardY, (float) areaW, cardH },
            juce::roundToInt(readParameter(audioProcessor, "waveform")),
            juce::roundToInt(readParameter(audioProcessor, "waveform2")),
            readParameter(audioProcessor, "wave_shaping"),
            readParameter(audioProcessor, "osc_balance"),
            readParameter(audioProcessor, "osc2_level"));
    }
    else if (pageNames[activePage] == "FILTER")
    {
        const auto cardY = (float) (top + cellH * 2 + 8);
        const auto cardH = designHeight - cardY - 30.0f;
        drawFilterResponsePreview(g, { (float) left, cardY, (float) areaW, cardH },
            juce::roundToInt(readParameter(audioProcessor, "filter_type")),
            readParameter(audioProcessor, "filter_cutoff", 1000.0f),
            readParameter(audioProcessor, "filter_resonance"));
    }
    else if (pageNames[activePage] == "MATRIX")
    {
        const auto cardY = (float) (top + cellH * 5 + 6);
        const auto cardH = designHeight - cardY - 24.0f;
        drawMatrixOverview(g, { (float) left, cardY, (float) areaW, cardH }, audioProcessor);
    }
    else if (pageNames[activePage] == "AFTERMATH")
    {
        const auto cardY = (float) (top + cellH * 5 + 6);
        const auto cardH = designHeight - cardY - 24.0f;
        drawFxOverview(g, { (float) left, cardY, (float) areaW, cardH }, audioProcessor);
    }
    else if (pageNames[activePage] == "MOD")
    {
        const auto cardY = (float) (top + cellH * 2 + 8);
        const auto cardH = designHeight - cardY - 30.0f;
        drawPsychoOverview(g, { (float) left, cardY, (float) areaW, cardH }, audioProcessor);
    }
    else if (pageNames[activePage] == "FINAL DECAY")
    {
        const auto cardY = (float) (top + cellH * 2 + 8);
        const auto cardH = designHeight - cardY - 30.0f;
        drawFinalDecayOverview(g, { (float) left, cardY, (float) areaW, cardH }, audioProcessor);
    }
}

void IllnessAudioProcessorEditor::timerCallback()
{
    repaint();
}

void IllnessAudioProcessorEditor::resized()
{
    // Store geometry in APVTS state so the host includes it in its normal
    // project/preset save cycle. Only write when changed to avoid needless churn.
    auto& pluginState = audioProcessor.parameters.state;
    if ((int) pluginState.getProperty("illnessEditorWidth", 1160) != getWidth())
        pluginState.setProperty("illnessEditorWidth", getWidth(), nullptr);
    if ((int) pluginState.getProperty("illnessEditorHeight", 900) != getHeight())
        pluginState.setProperty("illnessEditorHeight", getHeight(), nullptr);

    const auto scale = juce::jlimit(0.7f, 2.0f,
        juce::jmin((float) getWidth() / 1160.0f, (float) getHeight() / 900.0f));
    const auto px = [scale](float value) { return juce::roundToInt(value * scale); };

    const int margin = px(24.0f);
    const int gap = px(8.0f);
    const int buttonY = px(94.0f);
    const int buttonH = px(30.0f);
    const int pageButtonCount = (int) pageButtons.size();
    const int buttonW = pageButtonCount > 0
        ? (getWidth() - margin * 2 - gap * (pageButtonCount - 1)) / pageButtonCount
        : getWidth() - margin * 2;
    for (int i = 0; i < pageButtonCount; ++i)
        pageButtons[(size_t) i]->setBounds(margin + i * (buttonW + gap), buttonY, buttonW, buttonH);

    const int left = px(40.0f);
    const int top = px(184.0f);
    const int areaW = getWidth() - px(80.0f);
    const int areaH = getHeight() - px(224.0f);
    constexpr int columns = 5;
    constexpr int rows = 6;
    const int cellW = areaW / columns;
    const int cellH = areaH / rows;
    int index = 0;
    for (auto& control : controls)
    {
        if (control->page != pageNames[activePage])
            continue;
        const int col = index % columns;
        const int row = index / columns;
        const int x = left + col * cellW;
        const int y = top + row * cellH;
        control->label.setBounds(x + px(4.0f), y, cellW - px(8.0f), px(22.0f));
        control->label.setFont(juce::Font(juce::FontOptions(13.0f * scale, juce::Font::bold)));
        if (control->isChoice)
            control->combo.setBounds(x + px(12.0f), y + px(34.0f), cellW - px(24.0f), px(34.0f));
        else
        {
            control->slider.setBounds(x + px(8.0f), y + px(22.0f),
                                      cellW - px(16.0f), cellH - px(26.0f));
            // Keep the editable numeric value field proportional to the editor.
            control->slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false,
                                            px(82.0f), px(20.0f));
        }
        ++index;
    }
}
