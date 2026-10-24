// The check mode's Controller Pak section (stage A4 M6). Called by RunCheckData after the data block is filled
// (the game's pak names go through its character set). `dir`: a scratch folder for the pak files.

#pragma once

#include <string>

void CheckContPak(const std::string& dir);
