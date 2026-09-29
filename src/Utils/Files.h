#pragma once

#include <XexUtils.h>

namespace Files
{

bool IsRegularFile(const XexUtils::Fs::Path &path);

bool IsDirectory(const XexUtils::Fs::Path &path);

bool IsDvdAvailable();

XexUtils::Fs::Path ResolveSymlink(const XexUtils::Fs::Path &link);

XexUtils::Fs::Path DosPathToNtPath(const XexUtils::Fs::Path &dosPath);

}
