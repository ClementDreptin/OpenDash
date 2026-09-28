#include <XexUtils.h>
#include <imgui.h>
#include <string>
#include <vector>
#include <xtl.h>

#include "../Core/Exceptions.h"
#include "../Core/Scene.h"
#include "../UI/Renderer.h"
#include "../Utils/Files.h"
#include "GamesExplorer.h"

// NOTE:
// Right now, the background texture of each game is loaded ahead of time during the scan.
// This takes a significant amount of time (multiple seconds). If this ever becomes a
// problem, it would be better to lazy load the background textures as we scroll through
// the games.

const ImVec2 GamesExplorer::s_IconSize(42.0f, 32.0f);
const ImVec2 GamesExplorer::s_BackgroundSize(352.0f, 198.0f);

GamesExplorer::GamesExplorer()
    : m_SelectedGameIndex(0), m_Scanning(true)
{
    // Initiliaze the scanning lock.
    InitializeCriticalSection(&m_GamesLock);

    // Start a thread that will retrieve the games on the hard drive.
    m_ScanThread = XexUtils::Thread(ScanGamesThreadProc, this);
    if (!m_ScanThread)
    {
        DeleteCriticalSection(&m_GamesLock);
        uint32_t error = GetLastError();
        throw Exception("[GamesExplorer]: Couldn't create the scan thread (%X).", error);
    }
}

GamesExplorer::~GamesExplorer()
{
    // Wait for the scanning thread to finish if needed.
    if (m_ScanThread)
    {
        WaitForSingleObject(m_ScanThread, INFINITE);
        CloseHandle(m_ScanThread);
    }

    DeleteCriticalSection(&m_GamesLock);
}

void GamesExplorer::Render()
{
    // Retrieve the scanning state using the lock.
    bool scanning = false;
    EnterCriticalSection(&m_GamesLock);
    scanning = m_Scanning;
    LeaveCriticalSection(&m_GamesLock);

    // Render a loading state while scanning.
    if (scanning)
    {
        ImGui::Text("Loading games...");
        return;
    }

    // Render the games in the first column.
    ImVec2 listSize(ImGui::GetContentRegionAvail().x * 0.7f, ImGui::GetContentRegionAvail().y);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    ImGui::BeginChild("Game list", listSize, false, ImGuiWindowFlags_NavFlattened | ImGuiWindowFlags_AlwaysUseWindowPadding);
    RenderGameList();
    ImGui::EndChild();
    ImGui::PopStyleVar();

    // Draw a vertical separator in the gap between the two columns, replicating
    // ImGuiTableFlags_BordersInnerV from a table-based layout.
    ImVec2 listRectMin = ImGui::GetItemRectMin();
    ImVec2 listRectMax = ImGui::GetItemRectMax();
    float separatorX = listRectMax.x + ImGui::GetStyle().ItemSpacing.x * 0.5f;
    ImU32 separatorColor = ImGui::GetColorU32(ImGuiCol_Separator);
    ImGui::GetWindowDrawList()->AddLine(
        ImVec2(separatorX, listRectMin.y),
        ImVec2(separatorX, listRectMax.y),
        separatorColor
    );

    // Create a horizontal layout.
    ImGui::SameLine();

    // Render the current game info in the second column.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    ImGui::BeginChild("Game info", ImVec2(), false, ImGuiWindowFlags_AlwaysUseWindowPadding);
    RenderCurrentGameInfo();
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void GamesExplorer::RenderGameList()
{
    // If no games were found, just render a placeholder text.
    if (m_Games.empty())
    {
        ImGui::Text("No games found.");
        return;
    }

    // Render the list of games.
    for (size_t i = 0; i < m_Games.size(); i++)
    {
        // Create a selectable with an icon in it.

        const Game &game = m_Games[i];

        // Save the cursor position before creating the selectable.
        ImVec2 cursorPos = ImGui::GetCursorPos();

        // Create a selectable with an invisible text. It's invisible because it
        // starts with "##".
        std::string label = "##" + game.Name;
        ImGui::PushID(i);
        if (ImGui::Selectable(label.c_str(), m_SelectedGameIndex == i, 0, ImVec2(0.0f, s_IconSize.y)))
            XLaunchNewImage((game.DirPath / "default.xex").c_str(), 0);
        ImGui::PopID();

        if (ImGui::IsItemFocused())
            m_SelectedGameIndex = i;

        // Move the cursor back to where it was before creating the selectable so that
        // the next thing we push is at the beginning of the selectable.
        ImGui::SetCursorPos(cursorPos);

        // Add the icon.
        ImGui::Image(game.IconTexture.GetHandle(), s_IconSize);
        ImGui::SameLine();

        // Vertically align the text with the middle of the icon.
        ImGui::SetCursorPosY(cursorPos.y + (s_IconSize.y - ImGui::GetTextLineHeight()) * 0.5f);
        ImGui::Text(game.Name.c_str());
    }
}

void GamesExplorer::RenderCurrentGameInfo()
{
    if (m_Games.empty())
        return;

    const Game &game = m_Games[m_SelectedGameIndex];

    // Display some general info about the game.
    ImGui::Text("Directory:");
    ImGui::Text("%s", game.DirPath.c_str());
    ImGui::NewLine();
    ImGui::Text("Title ID:");
    ImGui::Text("%X", game.TitleId);

    // Display the background if it's available.
    if (game.BackgroundTexture)
    {
        ImGui::NewLine();
        ImGui::Text("Background:");
        ImGui::Image(game.BackgroundTexture->GetHandle(), s_BackgroundSize);
    }
}

void GamesExplorer::EnrichGameFromNxeart(Game &game)
{
    XASSERT(!game.DirPath.IsEmpty());

    // Check if the game ships with an nxeart file (all official games should).
    XexUtils::Fs::Path nxeartPath = game.DirPath / "nxeart";
    bool hasNxeart = Files::IsRegularFile(nxeartPath.c_str());
    if (!hasNxeart)
    {
        DebugPrint(
            "[GamesExplorer]: Warn: The game at %s doesn't contain an nxeart package.",
            game.DirPath.c_str()
        );
        return;
    }

    XexUtils::StfsPackage nxeart(nxeartPath);
    auto nxeartMetadata = nxeart.ReadMetadata();
    if (!nxeartMetadata)
        return;

    // Get the game's name.
    game.Name = XexUtils::Formatter::ToNarrow(nxeartMetadata->TitleName);

    // Get the game's title ID.
    game.TitleId = nxeartMetadata->ExecutionId.TitleId;

    // Mount the content of the nxeart package.
    std::string titleIdAsHexString = XexUtils::Formatter::Format("%X", game.TitleId);
    HRESULT hr = nxeart.Mount(titleIdAsHexString);
    if (FAILED(hr))
        return;

    // Make sure nxeslot.jpg is present.
    XexUtils::Fs::Path nxeSlotPath = titleIdAsHexString + ":\\nxeslot.jpg";
    bool hasNxeSlot = Files::IsRegularFile(nxeSlotPath.c_str());
    if (!hasNxeSlot)
    {
        DebugPrint(
            "[GamesExplorer]: Error: The nxeart package of %s exists but doesn't "
            "contain an nxeslot.jpg file.",
            game.DirPath.c_str()
        );
        return;
    }

    // Create the icon texture from nxeslot.jpg file.
    try
    {
        game.IconTexture = Texture(nxeSlotPath.c_str(), s_IconSize.x, s_IconSize.y);
    }
    catch (const Exception &exception)
    {
        (void)exception;
        DebugPrint(exception.what());
        return;
    }

    // Make sure nxebg.jpg is present.
    XexUtils::Fs::Path nxeBgPath = titleIdAsHexString + ":\\nxebg.jpg";
    bool hasNxeBg = Files::IsRegularFile(nxeBgPath.c_str());
    if (!hasNxeBg)
    {
        DebugPrint(
            "[GamesExplorer]: Error: The nxeart package of %s exists but doesn't "
            "contain an nxebg.jpg file.",
            game.DirPath.c_str()
        );
        return;
    }

    // Create the background texture from nxebg.jpg file.
    try
    {
        game.BackgroundTexture = Texture(nxeBgPath.c_str(), s_BackgroundSize.x, s_BackgroundSize.y);
    }
    catch (const Exception &exception)
    {
        (void)exception;
        DebugPrint(exception.what());
        return;
    }
}

GamesExplorer::Game::Game()
    : TitleId(0), IconTexture("game:\\assets\\images\\xex.png")
{
}

DWORD WINAPI GamesExplorer::ScanGamesThreadProc(void *pArgs)
{
    GamesExplorer *This = static_cast<GamesExplorer *>(pArgs);

    // List the files.
    auto files = CreateFileList();
    if (!files)
    {
        EnterCriticalSection(&This->m_GamesLock);
        This->m_Scanning = false;
        LeaveCriticalSection(&This->m_GamesLock);

        return 0;
    }

    // Build the list of games.
    std::vector<Game> games;
    for (size_t i = 0; i < files->size(); i++)
    {
        const auto &file = (*files)[i];

        // We are looking for directories...
        if (!(file.Attributes & FILE_ATTRIBUTE_DIRECTORY))
            continue;

        // ...that contain a file named default.xex.
        XexUtils::Fs::Path defaultXexPath = file.FullPath / "default.xex";
        bool hasDefaultXex = Files::IsRegularFile(defaultXexPath.c_str());
        if (!hasDefaultXex)
            continue;

        // Create the Game object.
        Game game;
        game.DirPath = file.FullPath;
        game.Name = file.FullPath.Filename().String();
        This->EnrichGameFromNxeart(game);

        // Push the Game object into the vector.
        games.emplace_back(std::move(game));
    }

    // Populate the games and tell the render thread we're done scanning.
    EnterCriticalSection(&This->m_GamesLock);
    This->m_Games = std::move(games);
    This->m_Scanning = false;
    LeaveCriticalSection(&This->m_GamesLock);

    return 0;
}

XexUtils::Optional<std::vector<XexUtils::Fs::File>> GamesExplorer::CreateFileList()
{
    // List the files in hdd:\Games.
    auto hddFiles = XexUtils::Fs::ReadDirectory("hdd:\\Games");

    // List the files in usb:\Games.
    auto usbFiles = XexUtils::Fs::ReadDirectory("usb:\\Games");

    // If there are no games in the hard drive, fallback to the USB.
    if (!hddFiles)
        return usbFiles;

    // If there are no games in the USB, fallback to the hard drive.
    if (!usbFiles)
        return hddFiles;

    // If both the hard drive and the USB contain games, concatenate the 2 lists of files.
    std::vector<XexUtils::Fs::File> files;
    files.reserve(hddFiles->size() + usbFiles->size());
    files.insert(files.end(), hddFiles->begin(), hddFiles->end());
    files.insert(files.end(), usbFiles->begin(), usbFiles->end());

    return files;
}
