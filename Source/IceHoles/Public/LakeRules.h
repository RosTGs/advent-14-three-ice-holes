#pragma once
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace lake
{
struct Rules
{
    int revision{}, dayMs{}, startHeat{}, heatGain{}, heatLoss{}, warningHeat{}, coldHeat{};
    int fireMs{}, wood{}, logMs{}, startTension{}, reelRate{}, releaseRate{}, safeLow{}, safeHigh{};
    int snapAt{}, snapMs{}, slackAt{}, slackMs{}, progressRate{}, coldPenaltyMs{}, seed{};
};
struct Spot
{
    int id{}, walkMs{}, minMs{}, maxMs{}, openMs{}, closeMs{};
    int surge1{}, surge2{}, surgeForce{}, grams{};
};
struct Profile
{
    Rules rules;
    std::array<Spot, 3> spots;
};
bool ReadProfile(std::string_view expeditionCsv, std::string_view spotsCsv,
                 std::string_view preset, Profile& out);

enum class Phase { Shore, Walking, Ice, Waiting, Bite, Hooked, Landed, Escaped, Won, Dark, Frozen };
enum class Cue { Ready, Walking, Arrived, Cast, FalseNibble, DoubleNod, Miss, HookSet, Surge,
                 Snap, Slack, Catch, Folded, Fed, EmptyWood, Delivered, Sunset, Cold };

int WarmthBand(int heat, const Rules& rules);
int AdvanceSeed(int seed);
int BiteDelay(int seed, const Spot& spot);
int SurgeAt(int elapsed, const Spot& spot);
// Both failure boundaries are exclusive. A zero estimate never cancels input.
int StayMs(int lightLeftMs, int heat, int loss, int travelMs);
int CastFloorMs(int waitMinMs, int openMs, int progressRate);
int NodFrame(int ageMs);

struct FRodState
{
    int biteAt{}, tension{}, progress{}, hookedMs{}, snapFor{}, slackFor{};
    bool held{};
    static bool CanHook(int age, int heat, const Rules& rules, const Spot& spot);
    Cue ReelMillisecond(const Rules& rules, const Spot& spot);
};
struct Fish { int spotId, grams; };

class Expedition
{
public:
    explicit Expedition(const Profile& profile);
    void Advance(int milliseconds);
    void Walk(int anchor);
    void Interact();
    void Hook(bool pressed);
    void Fold();
    void Feed();
    bool Active() const;
    const Profile data;
    Phase phase{Phase::Shore};
    Cue cue{Cue::Ready};
    FRodState rod;
    int now{}, heat{}, fire{}, wood{}, anchor{}, target{}, walkLeft{}, nextSeed{};
    std::vector<Fish> bag, delivered;
private:
    int castAt{};
    void Cast();
    void Step();
};
}
