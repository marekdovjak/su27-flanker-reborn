// What the menu's network page shows of this computer (.claude/docs/menu.md "The network game"): the host joined last,
// kept in the user's folder, and this computer's own address.
#pragma once

#include "app/CommandLine.h"

#include <string>
#include <string_view>

namespace reborn::app
{

// `last-host.txt`'s address; empty when there is none, or it is no address.
std::string readLastHost(const Options& options);
// Why it cannot be kept is logged.
void keepLastHost(const Options& options, std::string_view address);

// The address the other player joins: the first one the network reaches; empty without a network.
std::string ownAddress();

} // namespace reborn::app
