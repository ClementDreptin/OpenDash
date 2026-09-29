#include <XexUtils.h>

#include "../Core/Exceptions.h"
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

bool IsDvdAvailable()
{
    // The DeviceWatcher will create a "dvd:" symlink if a DVD is in the disc tray, so
    // we just check if this symlink exists.

    STRING linkName = {};
    OBJECT_ATTRIBUTES linkAttributes = {};
    RtlInitAnsiString(&linkName, "\\??\\dvd:");
    InitializeObjectAttributes(&linkAttributes, &linkName, OBJ_CASE_INSENSITIVE, nullptr);

    HANDLE handle = INVALID_HANDLE_VALUE;
    NTSTATUS status = NtOpenSymbolicLinkObject(&handle, &linkAttributes);
    NtClose(handle);

    return NT_SUCCESS(status);
}

XexUtils::Fs::Path ResolveSymlink(const XexUtils::Fs::Path &link)
{
    // If the symlink is "hdd:", its full name is "\??\hdd:".
    XexUtils::Fs::Path fullLink = "\\??" / link;

    // Create the link attributes.
    STRING linkName = {};
    OBJECT_ATTRIBUTES linkAttributes = {};
    RtlInitAnsiString(&linkName, fullLink.c_str());
    InitializeObjectAttributes(&linkAttributes, &linkName, OBJ_CASE_INSENSITIVE, nullptr);

    // Open the symlink.
    HANDLE handle = INVALID_HANDLE_VALUE;
    NTSTATUS status = NtOpenSymbolicLinkObject(&handle, &linkAttributes);
    if (!NT_SUCCESS(status))
    {
        NtClose(handle);
        throw Exception("[Files]: Couldn't open symlink %s: %X.", fullLink.c_str(), status);
    }

    // Get the symlink's target.
    STRING targetName = {};
    char targetPath[MAX_PATH] = {};
    targetName.Buffer = targetPath;
    targetName.Length = 0;
    targetName.MaxLength = sizeof(targetPath);
    status = NtQuerySymbolicLinkObject(handle, &targetName, nullptr);
    if (!NT_SUCCESS(status))
    {
        NtClose(handle);
        throw Exception("[Files]: Couldn't query symlink %s: %X.", fullLink.c_str(), status);
    }

    NtClose(handle);

    return targetPath;
}

XexUtils::Fs::Path DosPathToNtPath(const XexUtils::Fs::Path &dosPath)
{
    XexUtils::Fs::Path drive = dosPath.Drive();
    XASSERT(drive.IsEmpty() == false);

    XexUtils::Fs::Path deviceRoot = ResolveSymlink(drive);

    return deviceRoot / dosPath.RelativePath();
}

}
