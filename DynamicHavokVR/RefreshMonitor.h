#pragma once

#include "Configuration.h"
#include "SKSECompat.h"

class RefreshMonitor
{
public:
    static bool Start(
        const Configuration& configuration,
        SKSETaskInterface* taskInterface);
};
