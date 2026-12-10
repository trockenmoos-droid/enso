#pragma once

#include <juce_core/juce_core.h>

namespace enso
{
inline const juce::StringArray& rateNames()
{
    static const juce::StringArray names { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4",
                                           "Kreis = 1 Takt", "Kreis = 2 Takte" };
    return names;
}

inline const juce::StringArray& directionNames()
{
    static const juce::StringArray names { "Rechts", "Links", "Pendel" };
    return names;
}

/** Length of one step in quarter notes. */
inline double stepLengthPpq (int rateIndex, int numSteps, double barPpq) noexcept
{
    numSteps = juce::jmax (1, numSteps);
    switch (rateIndex)
    {
        case 0:  return 0.125;
        case 1:  return 1.0 / 6.0;
        case 2:  return 0.25;
        case 3:  return 1.0 / 3.0;
        case 4:  return 0.5;
        case 5:  return 1.0;
        case 6:  return barPpq / numSteps;
        case 7:  return 2.0 * barPpq / numSteps;
        default: return 0.25;
    }
}

inline int posMod (long long a, int m) noexcept
{
    const auto r = (int) (a % m);
    return r < 0 ? r + m : r;
}

/** Bar-aligned position (0 … steps-1) of the read head for global step counter k. */
inline int headIndex (long long k, int steps, int direction) noexcept
{
    steps = juce::jmax (1, steps);
    if (direction == 2 && steps > 1)
    {
        const int period = 2 * steps - 2;
        const int m = posMod (k, period);
        return m < steps ? m : period - m;
    }
    const int idx = posMod (k, steps);
    return direction == 1 ? (steps - idx) % steps : idx;
}

/** Which step of the drawn stroke is read: the drawing is turned by "rotation" steps. */
inline int strokeStep (int head, int steps, int rotation) noexcept
{
    return posMod ((long long) head + rotation, juce::jmax (1, steps));
}

} // namespace enso
