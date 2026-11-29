#include "SegmentController.h"
#include "NeoPixelModule.h"
#include "OpenKNX.h"
#include "colorhelper.h"
#include "knxprod.h"

// Constructor
SegmentController::SegmentController(NeoPixelBusModule* module)
    : _module(module)
{
}

// Destructor
SegmentController::~SegmentController()
{
}

// The start-stop dim ramp is time-based (see processActiveDimming); the step code only
// selects "until stop" (code 1) or a finite step of 1/2^(code-1) of the range.

// Process active start/stop dimming for all segments
void SegmentController::processActiveDimming()
{
    uint32_t now = millis();
    for (auto& segConfig : _module->_segments)
    {
        Segment* seg = segConfig.segment;
        if (!seg) continue;
        bool changed = false, finished = false;
        for (unsigned channel = 1; channel <= NeoPixelBusModule::SegmentConfig::CCT; ++channel)
        {
        auto& ramp = segConfig.ramps[channel];
        if (!ramp.active) continue;
        const int16_t delta = ramp.step(now, segConfig.dimmingDurationMs);
        bool stepDone = !ramp.active;
        if (!delta) { finished |= stepDone; continue; }
        changed = true;
        // Apply dimming based on active channel
        uint8_t r, g, b;
        switch (channel)
        {
            case NeoPixelBusModule::SegmentConfig::BRIGHTNESS:
            {
                // Ratchet the MASTER (intent) brightness, mirroring the absolute SegmentBrightness KO
                // (NeoPixelModule.cpp:1812-1830): keep savedBrightness (the pre-global baseline) in sync
                // and re-derive the render brightness from master. Writing only the render layer (old
                // behavior) lost the dim on the next cue switch or global-brightness recompute, which
                // broke the master cascade (P1) and the "live dim survives EM-stop" rule (conflict#1=b).
                int16_t newDesired = constrain((int16_t)segConfig.savedBrightness + delta, 0, 255);
                segConfig.savedBrightness = (uint8_t)newDesired;

                uint8_t globalB = _module->getGlobalBrightness();
                uint8_t effective = (globalB < 255) ? (uint8_t)((newDesired * globalB) / 255) : (uint8_t)newDesired;

                stepDone = stepDone || newDesired == 0 || newDesired == 255;
                seg->setMasterBrightness(effective);
                if (segConfig.emController.isRunning())
                    // EM owns the render brightness — re-derive it from the new master immediately.
                    segConfig.emController.reapplyMasterBrightness(seg);
                else
                    seg->setBrightness(effective);
                break;
            }

            case NeoPixelBusModule::SegmentConfig::CCT:
            {
                const size_t index = &segConfig - _module->_segments.data();
                uint16_t warm, cool;
                _module->cctRange(index, warm, cool);
                segConfig.dimmingCctPosition = constrain(int(segConfig.dimmingCctPosition) + delta, 0, 255);
                _module->applyCct(index, warm + (uint32_t(cool - warm) * segConfig.dimmingCctPosition + 127) / 255, segConfig.dimmingCctLevel);
                stepDone = stepDone || segConfig.dimmingCctPosition == 0 || segConfig.dimmingCctPosition == 255;
                _module->queueStatus(index + 1, false);
                break;
            }

            case NeoPixelBusModule::SegmentConfig::RED:
                stepDone = stepDone || (delta > 0 ? int(seg->getConfig().r()) + delta >= 255 : int(seg->getConfig().r()) + delta <= 0);
                applyColorChannelDimming(seg, 0, delta); // 0 = Red channel
                break;

            case NeoPixelBusModule::SegmentConfig::GREEN:
                stepDone = stepDone || (delta > 0 ? int(seg->getConfig().g()) + delta >= 255 : int(seg->getConfig().g()) + delta <= 0);
                applyColorChannelDimming(seg, 1, delta); // 1 = Green channel
                break;

            case NeoPixelBusModule::SegmentConfig::BLUE:
                stepDone = stepDone || (delta > 0 ? int(seg->getConfig().b()) + delta >= 255 : int(seg->getConfig().b()) + delta <= 0);
                applyColorChannelDimming(seg, 2, delta); // 2 = Blue channel
                break;

            case NeoPixelBusModule::SegmentConfig::WHITE:
            case NeoPixelBusModule::SegmentConfig::WARM_WHITE:
            case NeoPixelBusModule::SegmentConfig::COOL_WHITE:
            {
                uint8_t bytesPerLed = seg->getVirtualStrip()->getBytesPerLed();
                if (bytesPerLed == 4)
                {
                    // 4-channel RGBW: all white channels dim the single W
                    // Base: the configured primary colour (pixel 0 is brightness-scaled and black when off)
                    const EffectConfig& pc = seg->getConfig();
                    int16_t newW = constrain((int16_t)pc.w() + delta, 0, 255);
                    seg->setPrimaryWhiteLevel(newW);
                }
                else if (bytesPerLed == 5)
                {
                    // 5-channel RGBCCT: separate WW and CW
                    const EffectConfig& pc = seg->getConfig();
                    if (channel == NeoPixelBusModule::SegmentConfig::COOL_WHITE)
                    {
                        int16_t newCW = constrain((int16_t)pc.cw() + delta, 0, 255);
                        seg->setPrimaryWhiteChannels(pc.ww(), newCW);
                    }
                    else if (channel == NeoPixelBusModule::SegmentConfig::WARM_WHITE)
                    {
                        int16_t newWW = constrain((int16_t)pc.ww() + delta, 0, 255);
                        seg->setPrimaryWhiteChannels(newWW, pc.cw());
                    }
                    else
                    {
                        // Generic white = WW + CW (value of the W KO and the W status). The WW share and
                        // the range are taken at the ramp start (or after another command changed WW/CW),
                        // so rounding does not shift the colour temperature; from black the split matches
                        // the W KO (ww = w/2). Upward the ramp ends at 255 like the W KO; a ramp that
                        // starts above 255 runs up to the larger channel at 255.
                        const int16_t ww = pc.ww(), cw = pc.cw(), sum = ww + cw;
                        if (ww != segConfig.dimmingWhiteWW || cw != segConfig.dimmingWhiteCW)
                        {
                            segConfig.dimmingWhiteShare = sum ? (uint16_t)(((uint32_t)ww << 15) / sum) : 0x4000;
                            segConfig.dimmingWhiteScale = (sum > 255) ? 2 : 1; // 0..510 also in DIM_RAMP_FULL_MS
                        }
                        const int16_t scale = segConfig.dimmingWhiteScale;
                        // Upper end: no channel clips at this share
                        const uint32_t maxShare = std::max<uint32_t>(segConfig.dimmingWhiteShare, 0x8000u - segConfig.dimmingWhiteShare);
                        const int16_t limit = (int16_t)std::min<uint32_t>(255u * scale, (255u * 0x8000u) / maxShare);
                        const int16_t newSum = constrain((int16_t)(sum + delta * scale), 0, std::max<int16_t>(limit, sum));
                        const int16_t newWW = std::min<int16_t>(255, (int16_t)(((uint32_t)newSum * segConfig.dimmingWhiteShare + 0x3FFF) >> 15));
                        const int16_t newCW = std::min<int16_t>(255, (int16_t)(newSum - newWW));
                        segConfig.dimmingWhiteWW = newWW;
                        segConfig.dimmingWhiteCW = newCW;
                        seg->setPrimaryWhiteLevel(newSum);
                    }
                }
                break;
            }

            case NeoPixelBusModule::SegmentConfig::HUE:
            case NeoPixelBusModule::SegmentConfig::SATURATION:
            case NeoPixelBusModule::SegmentConfig::VALUE:
            {
                {
                    const EffectConfig& pc = seg->getConfig();
                    r = pc.r();
                    g = pc.g();
                    b = pc.b();
                    // Base on the stored H/S/V while it still describes the primary colour: deriving
                    // HSV from RGB loses hue and saturation at V = 0 and stalls the hue at low V.
                    uint8_t h = segConfig.currentH, s = segConfig.currentS, v = segConfig.currentV;
                    uint8_t cr, cg, cb;
                    ColorHelper::hsvToRGB(h, s, v, cr, cg, cb);
                    if (!segConfig.hsvTracked || cr != r || cg != g || cb != b) ColorHelper::rgbToHSV(r, g, b, h, s, v);

                    if (channel == NeoPixelBusModule::SegmentConfig::HUE)
                    {
                        h = (uint8_t)(h + delta); // Wraps automatically
                    }
                    else if (channel == NeoPixelBusModule::SegmentConfig::SATURATION)
                    {
                        int16_t newS = s + delta;
                        s = (uint8_t)constrain(newS, 0, 255);
                    }
                    else
                    { // VALUE
                        int16_t newV = v + delta;
                        v = (uint8_t)constrain(newV, 0, 255);
                    }

                    uint8_t newR, newG, newB;
                    if (channel == NeoPixelBusModule::SegmentConfig::SATURATION) stepDone = stepDone || s == 0 || s == 255;
                    if (channel == NeoPixelBusModule::SegmentConfig::VALUE) stepDone = stepDone || v == 0 || v == 255;
                    ColorHelper::hsvToRGB(h, s, v, newR, newG, newB);
                    segConfig.currentH = h;
                    segConfig.currentS = s;
                    segConfig.currentV = v;
                    segConfig.hsvTracked = true;

                    seg->setPrimaryRGB(newR, newG, newB);
                }
                break;
            }

            default:
                break;
        }
        if (stepDone) { ramp.active = false; finished = true; }
        }
        const size_t index = &segConfig - _module->_segments.data();
        if (changed) _module->captureDirectColor(index);
        if (changed || finished) _module->queueStatus(index + 1, false);
    }

}

// Segment KO processor wrapper
bool SegmentController::processSegmentKo(GroupObject& ko, uint16_t koNumber, uint8_t channel)
{
    // Set _channelIndex for NEO_KoCalcIndex macro
    uint8_t _channelIndex = channel;

    // Calculate KO index for this channel
    int koIndex = NEO_KoCalcIndex(koNumber);

    // Dispatch to appropriate handler
    switch (koIndex)
    {
        case NEO_KoR:
            processRedKo(channel, ko);
            return true;

        case NEO_KoG:
            processGreenKo(channel, ko);
            return true;

        case NEO_KoB:
            processBlueKo(channel, ko);
            return true;

        case NEO_KoW:
            processWhiteKo(channel, ko);
            return true;

        case NEO_KoCCT:
            processCctKo(channel, ko);
            return true;

        case NEO_KoH:
            processHueKo(channel, ko);
            return true;

        case NEO_KoS:
            processSaturationKo(channel, ko);
            return true;

        case NEO_KoV:
            processValueKo(channel, ko);
            return true;

        case NEO_KoHSV:
            processHsvKo(channel, ko);
            return true;

        default:
            return false; // KO not handled by segment controller
    }
}

// Individual KO handlers (implementations moved from NeoPixelModule.cpp)
void SegmentController::processRedKo(uint8_t channel, GroupObject& ko)
{
    uint8_t red = ko.value(DPT_Value_1_Ucount);
    processColorChannelKo(channel, ko, red, 0, "Red");
}

void SegmentController::processGreenKo(uint8_t channel, GroupObject& ko)
{
    uint8_t green = ko.value(DPT_Value_1_Ucount);
    processColorChannelKo(channel, ko, green, 1, "Green");
}

void SegmentController::processBlueKo(uint8_t channel, GroupObject& ko)
{
    uint8_t blue = ko.value(DPT_Value_1_Ucount);
    processColorChannelKo(channel, ko, blue, 2, "Blue");
}

void SegmentController::processWhiteKo(uint8_t channel, GroupObject& ko)
{
    uint8_t white = ko.value(DPT_Value_1_Ucount);
    processColorChannelKo(channel, ko, white, 3, "White");
}

void SegmentController::processCctKo(uint8_t channel, GroupObject& ko)
{
    uint16_t cct = ko.value(DPT_Value_Temp);
    logInfoP("Segment %d CCT: %dK", channel, cct);

    auto& cfg = _module->_segments[channel];
    Segment* targetSegment = cfg.segment;

    // Convert Kelvin to RGB
    uint8_t r, g, b;
    ColorHelper::kelvinToRGB(cct, r, g, b);
    targetSegment->setPrimaryColor(r, g, b, 0);

    // Save color for effect restore
    cfg.savedR = r;
    cfg.savedG = g;
    cfg.savedB = b;
    cfg.savedWW = 0;
    cfg.savedValid = true;
    cfg.savedLastWasEffect = false;

    // Send status feedback
    uint8_t _channelIndex = _module->getChannelIndex();
    _module->_channelIndex = channel;
    bool changed = KoNEO_CCTState.valueNoSendCompare(cct, DPT_Value_Temp);
    if (changed) KoNEO_CCTState.objectWritten();
    _module->_channelIndex = _channelIndex;
}

void SegmentController::processHueKo(uint8_t channel, GroupObject& ko)
{
    uint8_t hue = ko.value(DPT_Value_1_Ucount);
    processHsvChannelKo(channel, ko, hue, 0, "Hue");
}

void SegmentController::processSaturationKo(uint8_t channel, GroupObject& ko)
{
    uint8_t saturation = ko.value(DPT_Value_1_Ucount);
    processHsvChannelKo(channel, ko, saturation, 1, "Saturation");
}

void SegmentController::processValueKo(uint8_t channel, GroupObject& ko)
{
    uint8_t value = ko.value(DPT_Value_1_Ucount);
    processHsvChannelKo(channel, ko, value, 2, "Value");
}

void SegmentController::processHsvKo(uint8_t channel, GroupObject& ko)
{
    // Combined HSV KO - 3-byte value (H, S, V)
    uint32_t hsvValue = ko.value(DPT_Colour_RGB); // Using RGB DPT for 3-byte HSV data
    uint8_t h = (hsvValue >> 16) & 0xFF;
    uint8_t s = (hsvValue >> 8) & 0xFF;
    uint8_t v = hsvValue & 0xFF;

    logInfoP("Segment %d: HSV = H:%d S:%d V:%d", channel, h, s, v);

    auto& cfg = _module->_segments[channel];
    Segment* targetSegment = cfg.segment;

    // Update HSV state
    cfg.currentH = h;
    cfg.currentS = s;
    cfg.currentV = v;

    // Convert HSV to RGB
    uint8_t r, g, b;
    ColorHelper::hsvToRGB(h, s, v, r, g, b);

    // Update pending and saved RGB
    cfg.savedR = r;
    cfg.savedG = g;
    cfg.savedB = b;
    cfg.savedValid = true;

    // If Solid effect is running, update immediately
    if (targetSegment->getEffect() == EffectPool::getSolid())
    {
        targetSegment->setPrimaryColor(r, g, b, cfg.savedWW);
        logInfoP("Segment %d: Updated Solid effect with HSV->RGB (%d,%d,%d)", channel, r, g, b);
    }
    else
    {
        logInfoP("Segment %d: Stored pending HSV->RGB (%d,%d,%d)", channel, r, g, b);
    }

    // Send status feedback
    sendColorStatusFeedback(channel);
}

void SegmentController::startStopDimming(uint8_t channel, uint8_t dimmingChannel, uint8_t rel)
{
    if (channel >= _module->_segments.size() || dimmingChannel == 0 || dimmingChannel > NeoPixelBusModule::SegmentConfig::CCT || (rel & 0xf0)) return;
    auto& cfg = _module->_segments[channel];
    using C = NeoPixelBusModule::SegmentConfig;
    if (rel & 7)
    {
        // RGB and HSV share three components; native white and CCT share two.
        if (dimmingChannel >= C::RED && dimmingChannel <= C::BLUE)
            for (unsigned c = C::HUE; c <= C::VALUE; ++c) cfg.ramps[c].active = false;
        if (dimmingChannel >= C::HUE && dimmingChannel <= C::VALUE)
            for (unsigned c = C::RED; c <= C::BLUE; ++c) cfg.ramps[c].active = false;
        if (dimmingChannel == C::CCT || (dimmingChannel >= C::WHITE && dimmingChannel <= C::COOL_WHITE))
            for (unsigned c : {unsigned(C::WHITE), unsigned(C::WARM_WHITE), unsigned(C::COOL_WHITE), unsigned(C::CCT)})
                if (c != dimmingChannel) cfg.ramps[c].active = false;
        cfg.dimmingWhiteWW = -1;
    }
    cfg.ramps[dimmingChannel].start(rel, millis());

}

// ========== Helper Functions for Code Deduplication ==========

void SegmentController::applyColorChannelDimming(Segment* seg, uint8_t colorChannel, int16_t delta)
{
    // Base: the configured primary colour (pixel 0 is brightness-scaled and black when off)
    const EffectConfig& pc = seg->getConfig();
    uint8_t rgb[3] = {pc.r(), pc.g(), pc.b()};
    rgb[colorChannel] = (uint8_t)constrain((int16_t)rgb[colorChannel] + delta, 0, 255);

    seg->setPrimaryRGB(rgb[0], rgb[1], rgb[2]);
}

void SegmentController::processColorChannelKo(uint8_t channel, GroupObject& ko, uint8_t colorValue, uint8_t colorChannel, const char* channelName)
{
    logInfoP("Segment %d %s: %d", channel, channelName, colorValue);

    auto& cfg = _module->_segments[channel];
    Segment* targetSegment = cfg.segment;

    // Update saved values based on channel
    if (colorChannel == 0) // Red
    {
        cfg.savedR = colorValue;
        if (!cfg.savedValid)
        {
            cfg.savedG = 0;
            cfg.savedB = 0;
            cfg.savedWW = 0;
        }
    }
    else if (colorChannel == 1) // Green
    {
        cfg.savedG = colorValue;
        if (!cfg.savedValid)
        {
            cfg.savedR = 0;
            cfg.savedB = 0;
            cfg.savedWW = 0;
        }
    }
    else if (colorChannel == 2) // Blue
    {
        cfg.savedB = colorValue;
        if (!cfg.savedValid)
        {
            cfg.savedR = 0;
            cfg.savedG = 0;
            cfg.savedWW = 0;
        }
    }
    else if (colorChannel == 3) // White
    {
        cfg.savedWW = colorValue;
        if (!cfg.savedValid)
        {
            cfg.savedR = 0;
            cfg.savedG = 0;
            cfg.savedB = 0;
        }
    }

    cfg.savedValid = true;

    // If Solid effect is running, update immediately
    if (targetSegment->getEffect() == EffectPool::getSolid())
    {
        if (colorChannel == 3) // White channel for RGBW
            targetSegment->setPrimaryColor(cfg.savedR, cfg.savedG, cfg.savedB, colorValue);
        else // RGB channels
            targetSegment->setPrimaryColor(cfg.savedR, cfg.savedG, cfg.savedB, cfg.savedWW);
        logInfoP("Segment %d: Updated Solid effect color (%s=%d)", channel, channelName, colorValue);
    }
    else
    {
        logInfoP("Segment %d: Stored pending %s=%d (will apply when effect stops)", channel, channelName, colorValue);
    }

    // Send status feedback
    sendColorStatusFeedback(channel);
}

void SegmentController::processHsvChannelKo(uint8_t channel, GroupObject& ko, uint8_t hsvValue, uint8_t hsvChannel, const char* channelName)
{
    logInfoP("Segment %d %s: %d", channel, channelName, hsvValue);

    auto& cfg = _module->_segments[channel];
    Segment* targetSegment = cfg.segment;

    // Update HSV state based on channel
    if (hsvChannel == 0) // Hue
    {
        cfg.currentH = hsvValue;
    }
    else if (hsvChannel == 1) // Saturation
    {
        cfg.currentS = hsvValue;
    }
    else if (hsvChannel == 2) // Value
    {
        cfg.currentV = hsvValue;
    }

    // Convert current HSV to RGB
    uint8_t r, g, b;
    ColorHelper::hsvToRGB(cfg.currentH, cfg.currentS, cfg.currentV, r, g, b);

    // Update pending and saved RGB
    cfg.savedR = r;
    cfg.savedG = g;
    cfg.savedB = b;
    cfg.savedValid = true;

    // If Solid effect is running, update immediately
    if (targetSegment->getEffect() == EffectPool::getSolid())
    {
        targetSegment->setPrimaryColor(r, g, b, cfg.savedWW);
        logInfoP("Segment %d: Updated Solid effect with %s=%d -> RGB(%d,%d,%d)",
                 channel, channelName, hsvValue, r, g, b);
    }
    else
    {
        logInfoP("Segment %d: Stored pending %s=%d -> RGB(%d,%d,%d) (will apply when effect stops)",
                 channel, channelName, hsvValue, r, g, b);
    }

    // Send status feedback
    sendColorStatusFeedback(channel);
}

void SegmentController::sendColorStatusFeedback(uint8_t channel)
{
    auto& cfg = _module->_segments[channel];

    // Store original channel index and switch to target channel
    uint8_t originalChannelIndex = _module->getChannelIndex();
    _module->_channelIndex = channel;
    uint8_t _channelIndex = channel; // Local variable for KO macro expansion

    uint8_t r = cfg.savedR;
    uint8_t g = cfg.savedG;
    uint8_t b = cfg.savedB;

    // Send appropriate status feedback based on strip type
    if (_module->_virtualStrip && _module->_virtualStrip->getBytesPerLed() == 4)
    {
        // 4-channel RGBW feedback
        uint8_t w = cfg.savedWW;
        uint32_t rgbw = ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | w;
        bool changed = KoNEO_RGBWState.valueNoSendCompare(rgbw, DPT_Colour_RGBW);
        if (changed) KoNEO_RGBWState.objectWritten();
    }
    else
    {
        // 3-channel RGB feedback (also used for 5-channel RGBCCT)
        uint32_t rgb = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        bool changed = KoNEO_RGBState.valueNoSendCompare(rgb, DPT_Colour_RGB);
        if (changed) KoNEO_RGBState.objectWritten();
    }

    // Restore original channel index
    _module->_channelIndex = originalChannelIndex;
}
