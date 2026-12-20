#pragma once

#include "FlightModel.h"
#include "RandomSource.h"
#include <array>

namespace SimulationV2 {

enum class LandingKind { Telemark, TwoFeet, Support, Fall };

struct LandingParameters {
    double fallBase=.0003, fallIncrease=.30, fallCentre=1.035, fallWidth=.025;
    double supportBase=0, supportIncrease=.18, supportCentre=1.01, supportWidth=.035;
    double twoFeetBase=.035, twoFeetIncrease=.70, twoFeetCentre=.995, twoFeetWidth=.035;
    double crosswindFallPerMetrePerSecond=.003;
    double crosswindSupportPerMetrePerSecond=.008;
    double crosswindTwoFeetPerMetrePerSecond=.015;
    std::array<double,5> styleMean{{16.7556743,17.5556743,17.8356743,18.0036743,18.087674300000003}};
    std::array<double,4> landingPenalty{{0,2.6,5.6,8}};
    double sharedStyleDeviation=.35, judgeDeviation=.28;
    double judgeOutlierChance=.002;
    double highMarkCompression=0.44999999999999996;
    double difficultLandingStylePenalty=.25;
    double distanceStyleOffset=-.7, distanceStyleBelowK=10.5, distanceStyleAboveK=11;
    double imperfectStyleBase=.06, imperfectStyleIncrease=.15, imperfectStylePenalty=.65;
    void validate() const;
};

struct LandingProbabilities {
    std::array<double,4> values{}; // telemark, two feet, support, fall; sums to 1
};

class LandingModel {
public:
    explicit LandingModel(LandingParameters = {});
    LandingProbabilities probabilities(double distance, double realHs, double crosswind) const;
    // Trainings and trial rounds: nobody needs marks there, so most ordinary landings are on two feet.
    // Supports and falls stay as likely as in a contest.
    static constexpr double practiceTwoFeet=.70;
    static LandingProbabilities inPractice(LandingProbabilities);
    // A contest jump far shorter than what the same athlete usually reaches from the same gate:
    // some let it go and land on both feet, at worst every second one. A short jump from a low
    // gate is no failure, and a long one is never let go.
    static constexpr double mostGiveUp=.50;
    static double givingUp(double distance,double usual,double k); // share of them, 0..mostGiveUp
    LandingKind sample(double distance, double realHs, double crosswind, RandomSource &) const;
    static LandingKind sample(const LandingProbabilities &, RandomSource &);
    // Mark of a faultless athlete for this length and kind of landing, without any randomness.
    // What a real jump has less was lost for its style.
    double cleanMark(LandingKind, double distance, double k, double realHs, double nominalHs=0) const;
    std::array<double,5> judges(int landingClass, LandingKind, double distance, double k, double realHs, RandomSource &, double nominalHs=0) const;
    const LandingParameters &parameters() const { return config; }
private:
    double distanceEffect(double distance,double k,double realHs,double nominalHs) const;
    double difficulty(double distance,double realHs) const;
    LandingParameters config;
};

}
