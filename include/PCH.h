#pragma once

#include "RE/Skyrim.h"
#include "SKSE/SKSE.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include <ClibUtil/rng.hpp>
#include <ClibUtil/string.hpp>

#include "Settings.h"

namespace logger = SKSE::log;
using namespace std::literals;
