#pragma once

#include <XexUtils.h>
#include <imgui.h>
#include <string>
#include <vector>
#include <xtl.h>

#include "../Core/Scene.h"
#include "../UI/Renderer.h"

class GamesExplorer : public Scene
{
public:
    GamesExplorer();

    ~GamesExplorer();

    void Render() override;

private:
    struct Game
    {
        Game();

        XexUtils::Fs::Path DirPath;
        std::string Name;
        uint32_t TitleId;
        Texture IconTexture;
        XexUtils::Optional<Texture> BackgroundTexture;
    };

    std::vector<Game> m_Games;
    size_t m_SelectedGameIndex;
    HANDLE m_ScanThread;
    CRITICAL_SECTION m_GamesLock;
    bool m_Scanning;

    void RenderGameList();

    void RenderCurrentGameInfo();

    void EnrichGameFromNxeart(Game &game);

private:
    static const ImVec2 s_IconSize;
    static const ImVec2 s_BackgroundSize;

    static DWORD WINAPI ScanGamesThreadProc(void *pArgs);

    static XexUtils::Optional<std::vector<XexUtils::Fs::File>> CreateFileList();
};
