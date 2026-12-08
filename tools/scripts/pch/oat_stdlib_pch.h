#pragma once

// Precompiled header for tools/scripts/pch.lua (opt-in with --pch).
// It only holds standard library headers that are already included by most sources of the
// projects it is applied to. It is force-included, so no source file includes it by name;
// every source must keep including what it uses so the build stays correct without --pch.

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
