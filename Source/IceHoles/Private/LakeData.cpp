#include "LakeRules.h"
#include <algorithm>
#include <charconv>
#include <sstream>

namespace lake
{
namespace
{
template<size_t N>
bool Row(std::string_view csv, std::string_view expectedHeader, std::string_view key, std::array<int,N>& values)
{
    std::istringstream input{std::string(csv)};
    std::string line;
    if (!std::getline(input, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != expectedHeader) return false;
    bool found = false;
    while (std::getline(input, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string_view fields(line);
        const auto first = fields.find(',');
        if (fields.substr(0,first) != key) continue;
        if (found || first == fields.npos) return false;
        fields.remove_prefix(first+1);
        for (size_t i = 0; i < N; ++i)
        {
            const auto comma = fields.find(',');
            if ((comma == fields.npos) != (i+1 == N)) return false;
            const auto field = fields.substr(0,comma);
            const auto end = field.data()+field.size();
            const auto parsed = std::from_chars(field.data(),end,values[i]);
            if (parsed.ec != std::errc{} || parsed.ptr != end || values[i] < 0 || values[i] > 1000000) return false;
            if (comma != fields.npos) fields.remove_prefix(comma+1);
        }
        found = true;
    }
    return found;
}
}

bool ReadProfile(std::string_view expedition, std::string_view spots, std::string_view preset, Profile& out)
{
    if (preset != "Lake" && preset != "Bench") return false;
    constexpr auto rulesHeader = "Name,revision,dayMs,startHeat,heatGain,heatLoss,warningHeat,coldHeat,fireMs,wood,logMs,startTension,reelRate,releaseRate,safeLow,safeHigh,snapAt,snapMs,slackAt,slackMs,progressRate,coldPenaltyMs,seed";
    constexpr auto spotsHeader = "Name,spotId,walkMs,waitMinMs,waitMaxMs,hookOpenMs,hookCloseMs,surge1Ms,surge2Ms,surgeForce,catchGrams";
    std::array<int,22> v{};
    if (!Row(expedition,rulesHeader,preset,v)) return false;
    Profile p{};
    p.rules = {v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13],
               v[14],v[15],v[16],v[17],v[18],v[19],v[20],v[21]};
    const auto& r = p.rules;
    if (r.revision != 1 || r.dayMs == 0 || r.seed >= 65521 || r.coldHeat > r.warningHeat ||
        r.startTension > 100000 || r.slackAt >= r.safeLow || r.safeLow > r.safeHigh ||
        r.safeHigh >= r.snapAt || r.snapAt > 100000 || !r.snapMs || !r.slackMs ||
        !r.progressRate || r.wood > 1000) return false;
    constexpr const char* names[] = {"Reeds","Island","Drop"};
    for (int i=0; i<3; ++i)
    {
        const std::string key = std::string(preset == "Bench" ? "Bench" : "") + names[i];
        std::array<int,10> s{};
        if (!Row(spots,spotsHeader,key,s)) return false;
        if (s[0] != i+1 || s[1] == 0 || s[2] == 0 || s[2] > s[3] ||
            s[4] > s[5]-r.coldPenaltyMs || s[9] == 0) return false;
        p.spots[i] = {s[0],s[1],s[2],s[3],s[4],s[5],s[6],s[7],s[8],s[9]};
    }
    out = p;
    return true;
}
}
