#pragma once
#define KEY 0x33

template <unsigned int N>
struct obfuscator
{
    // m_data stores the obfuscated string.
    char m_data[N] = { 0 };

    // Using constexpr ensures that the strings
    // will be obfuscated in this
    // constructor function at compile time.
    constexpr obfuscator(const char* data)
    {
        //Implement encryption algorithm here.
        for (unsigned int i = 0; i < N; i++) {
            m_data[i] = data[i] ^ KEY;
        }
    }

    void deobfoscate(unsigned char* des) const {
        int i = 0;
        do {
            des[i] = m_data[i] ^ KEY;
            i++;
        } while (des[i - 1]);
    }
};


#define OBFUSCATE_STR(str) \
    []() -> char* { \
        constexpr auto size = sizeof(str)/sizeof(str[0]); \
        constexpr auto obfuscated_str = obfuscator<size>(str); \
        static char original_string[size]; \
        obfuscated_str.deobfoscate((unsigned char *)original_string); \
        return original_string; \
    }()


extern int g_current_renderer;

void ShowEditor();
bool IsEditor();
void Editor_OnFrame();


bool Editor_KeyPress(int key);
bool Editor_KeyRelease(int key);
bool Editor_KeyHold(int key);
bool Editor_MouseMove(int dx, int dy);
bool Editor_MouseWheel(int direction);
 
#pragma warning(disable:4995)
#include <imgui.h>
#pragma warning(default:4995)

namespace luabind
{
    class object;
}
 
struct ImguiWnd
{
    ImguiWnd(const char* name, bool* pOpen = nullptr) { Collapsed = !ImGui::Begin(name, pOpen); }
    ~ImguiWnd() { ImGui::End(); }

    bool Collapsed;
};


struct ImguiWndFlags
{
    ImguiWndFlags(const char* name, bool* pOpen, ImGuiWindowFlags& flags) { Collapsed = !ImGui::Begin(name, pOpen, flags); }
    ~ImguiWndFlags() { ImGui::End(); }

    bool Collapsed;
};

struct ImguiChieldWnd
{
    ImguiChieldWnd(const char* name, float posX, float posY) { Collapsed = !ImGui::BeginChild(name, ImVec2(posX, posY)); }
    void EndChield() { ImGui::EndChild(); }
    ~ImguiChieldWnd() { ImGui::EndChild(); }

    bool Collapsed;
};

xr_string to_string(const luabind::object& o, xr_string offset = xr_string());
xr_string toUtf8(const char* s);
xr_string Utf8ToWin1251(const char* s);

void MsgToALL(char* s, ...);