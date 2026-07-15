#pragma once

#include "Configuration.h"

class HavokSettings
{
public:
    [[nodiscard]] static bool Apply(
        float displayFrequencyHz,
        const Configuration& configuration);
};
