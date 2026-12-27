#include "LakeRules.h"
#include <algorithm>

namespace lake
{
int WarmthBand(int heat, const Rules& rules)
{
    return heat <= rules.coldHeat ? 2 : heat <= rules.warningHeat ? 1 : 0;
}

int AdvanceSeed(int seed) { return (seed * 251 + 17) % 65521; }
int StayMs(int lightLeftMs, int heat, int loss, int travelMs)
{
    const int light = std::max(0, lightLeftMs - 1);
    const int warm = loss > 0 ? std::max(0, heat - 1) / loss : light;
    return std::max(0, std::min(light, warm) - travelMs);
}

int CastFloorMs(int waitMinMs, int openMs, int progressRate)
{
    const int rate = std::max(1, progressRate);
    return waitMinMs + openMs + (99999 / rate + 1);
}

int NodFrame(int ageMs)
{
    if (ageMs < 0 || ageMs >= 420) return 0;
    if (ageMs < 115 || (ageMs >= 200 && ageMs < 335)) return 3;
    return 1;
}

int BiteDelay(int seed, const Spot& spot) { return spot.minMs + seed % (spot.maxMs - spot.minMs + 1); }
int SurgeAt(int elapsed, const Spot& spot)
{
    return elapsed > 0 && (elapsed == spot.surge1 || elapsed == spot.surge2) ? spot.surgeForce : 0;
}

bool FRodState::CanHook(int age, int heat, const Rules& rules, const Spot& spot)
{
    const int penalty = heat <= rules.coldHeat ? rules.coldPenaltyMs : 0;
    return age >= spot.openMs && age <= spot.closeMs - penalty;
}

Cue FRodState::ReelMillisecond(const Rules& r, const Spot& spot)
{
    ++hookedMs;
    const int surge = SurgeAt(hookedMs, spot);
    tension = std::clamp(tension + (held ? r.reelRate : -r.releaseRate)
                         + surge, 0, 100000);
    snapFor = tension >= r.snapAt ? snapFor + 1 : 0;
    slackFor = tension <= r.slackAt ? slackFor + 1 : 0;
    if (snapFor >= r.snapMs) return Cue::Snap;
    if (slackFor >= r.slackMs) return Cue::Slack;
    if (held && tension >= r.safeLow && tension <= r.safeHigh)
        progress = std::min(100000, progress + r.progressRate);
    if (progress == 100000) return Cue::Catch;
    return surge ? Cue::Surge : Cue::Ready;
}

Expedition::Expedition(const Profile& profile)
    : data(profile), heat(profile.rules.startHeat), fire(profile.rules.fireMs),
      wood(profile.rules.wood), nextSeed(profile.rules.seed) {}

bool Expedition::Active() const
{
    return phase != Phase::Won && phase != Phase::Dark && phase != Phase::Frozen;
}

void Expedition::Walk(int destination)
{
    if (anchor < 0 || anchor > 3 || destination < 0 || destination > 3 || destination == anchor) return;
    if (phase != Phase::Shore && phase != Phase::Ice && phase != Phase::Landed && phase != Phase::Escaped) return;
    if (anchor && destination) return; // Routes start or end at the camp.
    target = destination;
    walkLeft = data.spots[(anchor ? anchor : destination) - 1].walkMs;
    phase = Phase::Walking;
    cue = Cue::Walking;
}

void Expedition::Cast()
{
    const auto& spot = data.spots[anchor - 1];
    nextSeed = AdvanceSeed(nextSeed);
    castAt = now;
    rod = {};
    rod.biteAt = now + BiteDelay(nextSeed, spot);
    phase = Phase::Waiting;
    cue = Cue::Cast;
}

void Expedition::Interact()
{
    if (phase == Phase::Shore && !bag.empty())
    {
        delivered.insert(delivered.end(), bag.begin(), bag.end());
        bag.clear();
        phase = Phase::Won;
        cue = Cue::Delivered;
    }
    else if (phase == Phase::Ice || phase == Phase::Escaped || phase == Phase::Landed) Cast();
}

void Expedition::Hook(bool pressed)
{
    if (phase == Phase::Hooked) { rod.held = pressed; return; }
    if (!pressed || (phase != Phase::Waiting && phase != Phase::Bite)) return;
    if (phase == Phase::Bite && FRodState::CanHook(now - rod.biteAt, heat, data.rules, data.spots[anchor - 1]))
    {
        phase = Phase::Hooked;
        rod.held = true;
        rod.tension = data.rules.startTension;
        cue = Cue::HookSet;
    }
    else { phase = Phase::Escaped; cue = Cue::Miss; }
}

void Expedition::Fold()
{
    if (phase == Phase::Waiting || phase == Phase::Bite || phase == Phase::Hooked ||
        phase == Phase::Landed || phase == Phase::Escaped)
    {
        rod.held = false;
        phase = Phase::Ice;
        cue = Cue::Folded;
    }
}

void Expedition::Feed()
{
    if (phase != Phase::Shore) return;
    if (wood == 0) { cue = Cue::EmptyWood; return; }
    --wood;
    fire += data.rules.logMs;
    cue = Cue::Fed;
}

void Expedition::Step()
{
    ++now;
    const Rules& r = data.rules;
    const bool warm = phase == Phase::Shore && fire > 0;
    heat = std::clamp(heat + (warm ? r.heatGain : -r.heatLoss), 0, 1000000);
    fire = std::max(0, fire - 1);
    if (now >= r.dayMs) { phase = Phase::Dark; cue = Cue::Sunset; return; }
    if (heat == 0) { phase = Phase::Frozen; cue = Cue::Cold; return; }
    if (phase == Phase::Walking && walkLeft > 0 && --walkLeft == 0)
    {
        anchor = target;
        phase = anchor == 0 ? Phase::Shore : Phase::Ice;
        cue = Cue::Arrived;
    }
    else if (phase == Phase::Waiting)
    {
        if (now == castAt + (rod.biteAt - castAt) / 2) cue = Cue::FalseNibble;
        if (now >= rod.biteAt) { phase = Phase::Bite; cue = Cue::DoubleNod; }
    }
    else if (phase == Phase::Bite && now - rod.biteAt > data.spots[anchor-1].closeMs -
             (heat <= r.coldHeat ? r.coldPenaltyMs : 0))
    {
        phase = Phase::Escaped;
        cue = Cue::Miss;
    }
    else if (phase == Phase::Hooked)
    {
        const Spot& spot = data.spots[anchor - 1];
        const Cue result = rod.ReelMillisecond(r, spot);
        if (result == Cue::Ready) return;
        cue = result;
        if (cue == Cue::Slack || cue == Cue::Snap) phase = Phase::Escaped;
        if (cue == Cue::Catch)
        {
            bag.push_back({spot.id, spot.grams});
            phase = Phase::Landed;
        }
    }
}

void Expedition::Advance(int milliseconds)
{
    for (int i = 0; i < milliseconds && Active(); ++i) Step();
}
}
