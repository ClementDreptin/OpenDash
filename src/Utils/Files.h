#pragma once

#include <XexUtils.h>

namespace Files
{

bool IsRegularFile(const XexUtils::Fs::Path &path);

bool IsDirectory(const XexUtils::Fs::Path &path);

bool IsDvdAvailable();

}
