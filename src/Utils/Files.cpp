#include <XexUtils.h>

#include "Files.h"

namespace Files
{

bool IsRegularFile(const XexUtils::Fs::Path &path)
{
    FILE_ATTRIBUTE attributes = GetFileAttributes(path.c_str());

    // If the file doesn't exist, it's not a regular file.
    if (attributes == 0xFFFFFFFF)
        return false;

    // Regular files stored on the hard drive will typically have the FILE_ATTRIBUTE_NORMAL
    // attribute but regular files stored on the USB don't have attributes at all, only
    // directories do. If a file was extracted from a ZIP, it has the FILE_ATTRIBUTE_ARCHIVE
    // attribute. The most reliable way to detect that a file is a regular file seems to
    // be just "it's not a directory".
    return attributes != FILE_ATTRIBUTE_DIRECTORY;
}

bool IsDirectory(const XexUtils::Fs::Path &path)
{
    FILE_ATTRIBUTE attributes = GetFileAttributes(path.c_str());

    // If the file doesn't exist, it's not a directory.
    if (attributes == 0xFFFFFFFF)
        return false;

    return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

}
