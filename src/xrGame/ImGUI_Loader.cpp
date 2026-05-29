#include "stdafx.h"
#include "ImGUI_Loader.h"

#include "Level.h"
#include "xr_level_controller.h"
#include "../xrEngine/xr_input.h"
#include "ImUtils.h"
#include "script_engine.h"

static bool isAlt = false;
ENGINE_API extern EditorStage imgui_stage;

bool IsEditorActive()
{
    if (g_current_renderer != 4)   return false;
    if (g_dedicated_server)        return false;
    return imgui_stage == EditorStage::Full || (imgui_stage == EditorStage::Light && isAlt);
}

bool IsEditor() { return imgui_stage != EditorStage::None; }


void ShowWeatherEditor();
void ShowLog();
// void RenderSearchManagerWindow();

bool show_weather_window = false;
bool show_spawn_window = false;
bool show_logs = false;
// bool show_checkent = false;

#include "game_cl_freemp.h"
 
enum ImSurgeType
{
    eStart,
    eEnd
};

enum ImLocalEvents
{
    EventSurge,
    EventPsiStorm
};

extern void SurgeStart()
{
    SafeFunctor<void> funct;
    if (ai().script_engine().functor("mp_events.surge_run", funct))
        funct();
}
 
extern void SurgeEnd()
{
    SafeFunctor<void> funct;
    if (ai().script_engine().functor("mp_events.surge_stop", funct))
        funct();
}

extern void PsiSurgeStart()
{
    SafeFunctor<void> funct;
    if (ai().script_engine().functor("mp_events.psi_storm_run", funct))
        funct();
}

extern void PsiSurgeEnd()
{
    SafeFunctor<void> funct;
    if (ai().script_engine().functor("mp_events.psi_storm_stop", funct))
        funct();
}

void ImGUIReciveMessages(NET_Packet& P)
{
    if (OnServer())
    {
        u32 Type = P.r_u32();
        switch (Type)
        {
            case EventSurge:
            {
                 u8 StartOrEnd = P.r_u8();

                 if (StartOrEnd == eStart)
                 {
                      SurgeStart();
                 }
                 else if (StartOrEnd == eEnd)
                 {
                      SurgeEnd();
                 }
            }
            break;

            case EventPsiStorm:
            {
                u8 StartOrEnd = P.r_u8();

                if (StartOrEnd == eStart)
                {
                    PsiSurgeStart();
                }
                else if (StartOrEnd == eEnd)
                {
                    PsiSurgeEnd();
                }
            }break;
        }
    }   
}

extern void BlackTheme();
extern void RedTheme();


enum class StyleTheme : bool
{
    eBlack = true,
    eRed = false
};

StyleTheme imgui_style_InGame = StyleTheme::eBlack;

void ShowTopUIButtons()
{
    extern bool StartCapture;

    if (ImGui::Button("dark Theme"))
    {
        BlackTheme();
        imgui_style_InGame = StyleTheme::eBlack;
    }
    ImGui::SameLine();

    if (ImGui::Button("red Theme"))
    {
        RedTheme();
        imgui_style_InGame = StyleTheme::eRed;
    }
    ImGui::SameLine();

    if (ImGui::Button(OBFUSCATE_STR("Run optick"))) StartCapture = true;
    ImGui::SameLine();

    if (ImGui::Button(OBFUSCATE_STR("Run Surge")))
    {
        NET_Packet P;
        P.w_begin(M_IMGUI_EVENT);
        P.w_u32(EventSurge);
        P.w_u32(eStart);
        Level().Send(P, net_flags(TRUE, TRUE));
    };
    ImGui::SameLine();

    if (ImGui::Button(OBFUSCATE_STR("Stop Surge")))
    {
        NET_Packet P;
        P.w_begin(M_IMGUI_EVENT);
        P.w_u32(EventSurge);
        P.w_u32(eEnd);
        Level().Send(P, net_flags(TRUE, TRUE));
    };

    ImGui::SameLine();
    if (ImGui::Button(OBFUSCATE_STR("Run Psi Storm")))
    {
        NET_Packet P;
        P.w_begin(M_IMGUI_EVENT);
        P.w_u32(EventPsiStorm);
        P.w_u32(eStart);
        Level().Send(P, net_flags(TRUE, TRUE));
    };
    ImGui::SameLine();

    if (ImGui::Button(OBFUSCATE_STR("Stop Psi Storm")))
    {
        NET_Packet P;
        P.w_begin(M_IMGUI_EVENT);
        P.w_u32(EventPsiStorm);
        P.w_u32(eEnd);
        Level().Send(P, net_flags(TRUE, TRUE));
    };

}

void ShowEditor()
{ 
    if (g_current_renderer != 4)        return;
    if (imgui_stage == EditorStage::None) return;


    static ImVec2 window_size(1280, 1024);
    static ImVec2 screen_size(1920, 1080);

    static float WindowOffsetX = 0.024f;
    static float WindowOffsetY = 0.024f;
   
    // static ImVec2 window_pos = ImVec2(
    //     (screen_size.x - window_size.x) * WindowOffsetX,
    //     (screen_size.y - window_size.y) * WindowOffsetY
    // );
 
    // ImGui::SetNextWindowPos(window_pos, ImGuiCond_Always);
    // ImGui::SetNextWindowSize(window_size, ImGuiCond_Always);

    auto flags =  ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;  
   
    if (ImGui::Begin( OBFUSCATE_STR( "Centered Window" ), nullptr, flags))
    {
        ImGui::BeginChild( OBFUSCATE_STR("Chield Main Wnd", ImVec2(screen_size.x, screen_size.y)) );


        ImGui::Text(OBFUSCATE_STR(u8"Folk Solynka Tools MP"));
        ShowTopUIButtons();

        if (ImGui::BeginTabBar("Central Menu"))
        {
            if (ImGui::BeginTabItem(OBFUSCATE_STR ("IXray-Spawner") ))
            {
                RenderSpawnManagerWindow();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(OBFUSCATE_STR("IXray - Searcher")  ))
            {
                RenderSearchManagerWindow();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem(OBFUSCATE_STR ( "Log") ))
            {
                ShowLog();
                ImGui::EndTabItem();
            }
 
            if (ImGui::BeginTabItem(OBFUSCATE_STR( "Weather" ) ))
            {
                ShowWeatherEditor();
                ImGui::EndTabItem();
            }


            ImGui::EndTabBar();
        }
       

        ImGui::EndChild();
        ImGui::End();
    }
}

bool isRControl = false, isLControl = false, isRShift = false, isLShift = false;

bool Editor_KeyPress(int key)
{
    if (g_current_renderer != 4)                           return false;
    if (g_dedicated_server)                                return false;
    if (!Level().game || !Level().game->local_player)      return false;

    if (!Level().game->local_player->testFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS))
    {
        imgui_stage = EditorStage::None;
        return false;
    }

    switch (key)
    {
        case (DIK_F12):
        {
            if (imgui_stage == EditorStage::Full)
                imgui_stage = EditorStage::None;
            else
                imgui_stage = EditorStage::Full;
         }break;

        case (DIK_ESCAPE):
        {
            if (imgui_stage == EditorStage::Full || imgui_stage == EditorStage::Light)
            {
                imgui_stage = EditorStage::None;
                return true;
            }
        }break;
    }

    if (!IsEditorActive()) return false;

    ImGuiIO& io = ImGui::GetIO();
    io.MouseDrawCursor = true;

    switch (key)
    {
        case DIK_RALT:
        case DIK_LALT:
        case DIK_F12:
            break;
        case DIK_RCONTROL:
            isRControl = true;
            io.KeyCtrl = true;
            break;
        case DIK_LCONTROL:
            isLControl = true;
            io.KeyCtrl = true;
            break;
        case DIK_RSHIFT:
            isRShift = true;
            io.KeyShift = true;
            break;
        case DIK_LSHIFT:
            isLShift = true;
            io.KeyShift = true;
            break;
        case MOUSE_1:
            io.MouseDown[0] = true;
            break;
        case MOUSE_2:
            io.MouseDown[1] = true;
            break;
        case MOUSE_3:
            io.MouseDown[2] = true;
            break;
        case DIK_NUMPAD0:
            io.AddInputCharacter('0');
            break;
        case DIK_NUMPAD1:
            io.AddInputCharacter('1');
            break;
        case DIK_NUMPAD2:
            io.AddInputCharacter('2');
            break;
        case DIK_NUMPAD3:
            io.AddInputCharacter('3');
            break;
        case DIK_NUMPAD4:
            io.AddInputCharacter('4');
            break;
        case DIK_NUMPAD5:
            io.AddInputCharacter('5');
            break;
        case DIK_NUMPAD6:
            io.AddInputCharacter('6');
            break;
        case DIK_NUMPAD7:
            io.AddInputCharacter('7');
            break;
        case DIK_NUMPAD8:
            io.AddInputCharacter('8');
            break;
        case DIK_NUMPAD9:
            io.AddInputCharacter('9');
            break;

        default:
            if (key < 512)
                io.KeysDown[key] = true;
            if (key == DIK_SPACE && (pInput->iGetAsyncKeyState(DIK_RWIN) || pInput->iGetAsyncKeyState(DIK_LWIN)))
                ActivateKeyboardLayout((HKL)HKL_NEXT, 0);
            else {
                uint16_t ch[1];
                int n = pInput->scancodeToChar(key, ch);
                if (n > 0) {
                    wchar_t buf;
                    MultiByteToWideChar(CP_ACP, 0, (char*)ch, n, &buf, 1);
                    io.AddInputCharacter(buf);
                }
            }
    }
    return true;
}

bool Editor_KeyRelease(int key)
{
    if (g_current_renderer != 4)   return false;
    if (g_dedicated_server)        return false;

    bool active = IsEditorActive();

    ImGuiIO& io = ImGui::GetIO();
    if (!active)
        io.MouseDrawCursor = false;

    switch (key) {
    case DIK_RCONTROL:
        isRControl = false;
        io.KeyCtrl = isRControl || isLControl;
        break;
    case DIK_LCONTROL:
        isLControl = false;
        io.KeyCtrl = isRControl || isLControl;
        break;
    case DIK_RSHIFT:
        isRShift = false;
        io.KeyShift = isRShift || isLShift;
        break;
    case DIK_LSHIFT:
        isLShift = false;
        io.KeyShift = isRShift || isLShift;
        break;
    case MOUSE_1:
        io.MouseDown[0] = false;
        break;
    case MOUSE_2:
        io.MouseDown[1] = false;
        break;
    case MOUSE_3:
        io.MouseDown[2] = false;
        break;
    default:
        if (key < 512)
            io.KeysDown[key] = false;
    }
    return active;
}

bool Editor_KeyHold(int key)
{
    if (g_current_renderer != 4)        return false;
    if (!IsEditorActive())              return false;
    return true;
}

bool Editor_MouseMove(int dx, int dy)
{
    if (g_current_renderer != 4) return false;
    if (!IsEditorActive())       return false;

    // ImGuiIO& io = ImGui::GetIO();
    // POINT p;
    // GetCursorPos(&p);
    // io.MousePos.x = p.x;
    // io.MousePos.y = p.y;
    return true;
}

//static int s_direction{};

bool Editor_MouseWheel(int direction)
{
    if (g_current_renderer != 4) return false;
    if (!IsEditorActive())       return false;

    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseWheelEvent(0.0f, direction > 0 ? 1.0f : -1.0f);
    return true;
}

void Editor_OnFrame()
{
    //if (g_current_renderer != 4) return;

    //if (s_direction)
    //{
    //    ImGuiIO& io = ImGui::GetIO();

    //    io.MouseWheel += s_direction > 0 ? +1.0f : -1.0f;
    //    s_direction = 0;
    //}
}
 
xr_string toUtf8(const char* s)
{
    // TO ACP
    static xr_vector<wchar_t> buf;
    int n = MultiByteToWideChar(CP_ACP, 0, s, -1, nullptr, 0);
    buf.resize(n);
    MultiByteToWideChar(CP_ACP, 0, s, -1, &buf[0], buf.size());

    // TO UTF8
    xr_string result;
    n = WideCharToMultiByte(CP_UTF8, 0, &buf[0], buf.size(), nullptr, 0, nullptr, nullptr);
    result.resize(n);
    n = WideCharToMultiByte(CP_UTF8, 0, &buf[0], buf.size(), &result[0], result.size(), nullptr, nullptr);
    return result;
}