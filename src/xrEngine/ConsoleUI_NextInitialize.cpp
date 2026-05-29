#include "stdafx.h"
#include "ConsoleUI.h"
#include "imgui.h"
#include "FontGenerated.h"

void ApplyRGBTheme(float R, float G, float B)
{
	ImGuiStyle& style = ImGui::GetStyle();
	ImVec4* colors = style.Colors;

	auto Shade = [&](float mul, float alpha = 1.0f)
		{
			return ImVec4(R * mul, G * mul, B * mul, alpha);
		};


	// Фоны
	colors[ImGuiCol_WindowBg] = Shade(0.8f, 1.0f);
	colors[ImGuiCol_ChildBg] = Shade(0.7f, 0.95f);
	colors[ImGuiCol_PopupBg] = Shade(0.9f, 0.92f);
	colors[ImGuiCol_DockingEmptyBg] = Shade(0.85f, 0.9f);

	// Бордеры
	colors[ImGuiCol_Border] = Shade(0.6f, 0.6f);
	colors[ImGuiCol_BorderShadow] = Shade(0.4f, 0.3f);
	colors[ImGuiCol_TableBorderStrong] = Shade(0.6f, 1.0f);
	colors[ImGuiCol_TableBorderLight] = Shade(0.6f, 0.5f);

	// Фреймы
	colors[ImGuiCol_FrameBg] = Shade(0.7f, 0.54f);
	colors[ImGuiCol_FrameBgHovered] = Shade(1.0f, 0.60f);
	colors[ImGuiCol_FrameBgActive] = Shade(1.3f, 1.0f);

	// Заголовки
	colors[ImGuiCol_TitleBg] = Shade(0.6f, 1.0f);
	colors[ImGuiCol_TitleBgActive] = Shade(0.75f, 1.0f);
	colors[ImGuiCol_TitleBgCollapsed] = Shade(0.45f, 1.0f);

	// Кнопки
	colors[ImGuiCol_Button] = Shade(0.7f, 0.54f);
	colors[ImGuiCol_ButtonHovered] = Shade(1.0f, 0.60f);
	colors[ImGuiCol_ButtonActive] = Shade(1.3f, 1.0f);

	// Заголовки элементов (деревья, коллапсеры)
	colors[ImGuiCol_Header] = Shade(0.6f, 0.52f);
	colors[ImGuiCol_HeaderHovered] = Shade(0.9f, 0.36f);
	colors[ImGuiCol_HeaderActive] = Shade(1.2f, 1.0f);

	// Слайдеры и чекбоксы
	colors[ImGuiCol_SliderGrab] = Shade(1.0f, 0.70f);
	colors[ImGuiCol_SliderGrabActive] = Shade(1.2f, 1.0f);
	colors[ImGuiCol_CheckMark] = Shade(2.5f, 1.0f);

	// Табы
	colors[ImGuiCol_Tab] = Shade(0.5f, 0.52f);
	colors[ImGuiCol_TabHovered] = Shade(0.8f, 1.0f);
	colors[ImGuiCol_TabActive] = Shade(1.0f, 0.70f);
	colors[ImGuiCol_TabUnfocused] = Shade(0.4f, 0.52f);
	colors[ImGuiCol_TabUnfocusedActive] = Shade(0.6f, 1.0f);

	// Скроллбары
	colors[ImGuiCol_ScrollbarBg] = Shade(0.6f, 0.8f);
	colors[ImGuiCol_ScrollbarGrab] = Shade(0.7f, 0.54f);
	colors[ImGuiCol_ScrollbarGrabHovered] = Shade(1.0f, 0.60f);
	colors[ImGuiCol_ScrollbarGrabActive] = Shade(1.3f, 1.0f);

	// Разделители
	colors[ImGuiCol_Separator] = Shade(0.6f, 0.6f);
	colors[ImGuiCol_SeparatorHovered] = Shade(1.0f, 0.6f);
	colors[ImGuiCol_SeparatorActive] = Shade(1.2f, 1.0f);
	colors[ImGuiCol_ResizeGrip] = Shade(0.5f, 0.5f);
	colors[ImGuiCol_ResizeGripHovered] = Shade(0.8f, 0.7f);
	colors[ImGuiCol_ResizeGripActive] = Shade(1.0f, 1.0f);

	// Таблицы
	colors[ImGuiCol_TableHeaderBg] = Shade(0.7f, 0.8f);
	colors[ImGuiCol_TableRowBg] = Shade(0.85f, 0.5f);
	colors[ImGuiCol_TableRowBgAlt] = Shade(0.75f, 0.5f);

	// Графики
	colors[ImGuiCol_PlotLines] = Shade(1.0f, 0.7f);
	colors[ImGuiCol_PlotLinesHovered] = Shade(1.5f, 1.0f);
	colors[ImGuiCol_PlotHistogram] = Shade(0.9f, 0.7f);
	colors[ImGuiCol_PlotHistogramHovered] = Shade(1.2f, 1.0f);

	// Выделения и drag&drop
	colors[ImGuiCol_TextSelectedBg] = Shade(0.7f, 0.35f);
	colors[ImGuiCol_DragDropTarget] = Shade(1.0f, 0.9f);

	// Навигация и модальные
	colors[ImGuiCol_NavHighlight] = Shade(1.0f, 1.0f);
	colors[ImGuiCol_NavWindowingHighlight] = Shade(0.8f, 0.8f);
	colors[ImGuiCol_NavWindowingDimBg] = Shade(0.0f, 0.5f);
	colors[ImGuiCol_ModalWindowDimBg] = Shade(0.0f, 0.6f);

	// Текст
	colors[ImGuiCol_Text] = ImVec4(1.0f, 0.95f, 0.95f, 1.0f);
	colors[ImGuiCol_TextDisabled] = Shade(0.35f, 1.0f);

}

void BlackTheme()
{
 	ImVec4* colors = ImGui::GetStyle().Colors;

	colors[ImGuiCol_ChildBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
	colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.24f);
	colors[ImGuiCol_FrameBgHovered] = ImVec4(0.19f, 0.19f, 0.19f, 0.54f);
	colors[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.22f, 0.23f, 1.00f);
	colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);
	colors[ImGuiCol_ScrollbarBg] = ImVec4(0.05f, 0.05f, 0.05f, 0.54f);
	colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.34f, 0.34f, 0.34f, 0.54f);
	colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.40f, 0.40f, 0.40f, 0.54f);
	colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.56f, 0.56f, 0.56f, 0.54f);
	colors[ImGuiCol_SliderGrab] = ImVec4(0.34f, 0.34f, 0.34f, 0.54f);
	colors[ImGuiCol_SliderGrabActive] = ImVec4(0.56f, 0.56f, 0.56f, 0.54f);
	colors[ImGuiCol_HeaderActive] = ImVec4(0.20f, 0.22f, 0.23f, 0.33f);
	colors[ImGuiCol_Separator] = ImVec4(0.28f, 0.28f, 0.28f, 0.29f);
	colors[ImGuiCol_SeparatorHovered] = ImVec4(0.44f, 0.44f, 0.44f, 0.29f);
	colors[ImGuiCol_SeparatorActive] = ImVec4(0.40f, 0.44f, 0.47f, 1.00f);
	colors[ImGuiCol_ResizeGrip] = ImVec4(0.28f, 0.28f, 0.28f, 0.29f);
	colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.44f, 0.44f, 0.44f, 0.29f);
	colors[ImGuiCol_ResizeGripActive] = ImVec4(0.40f, 0.44f, 0.47f, 1.00f);
	colors[ImGuiCol_Tab] = ImVec4(0.00f, 0.00f, 0.00f, 0.52f);
	colors[ImGuiCol_DragDropTarget] = ImVec4(0.33f, 0.67f, 0.86f, 1.00f);
	colors[ImGuiCol_NavHighlight] = ImVec4(0.00f, 0.00f, 0.30f, 1.00f);
	colors[ImGuiCol_NavWindowingHighlight] = ImVec4(0.00f, 0.00f, 0.30f, 0.70f);
	colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.00f, 0.00f, 0.30f, 0.20f);
	colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.00f, 0.00f, 0.30f, 0.35f);

	colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.10f, 0.10f, 1.00f);
	colors[ImGuiCol_MenuBarBg] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
	colors[ImGuiCol_Text] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
	colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);
	colors[ImGuiCol_TextSelectedBg] = ImVec4(0.20f, 0.22f, 0.23f, 1.00f);
	colors[ImGuiCol_TableHeaderBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.52f);
	colors[ImGuiCol_TableBorderStrong] = ImVec4(0.00f, 0.00f, 0.00f, 0.52f);
	colors[ImGuiCol_TableBorderLight] = ImVec4(0.28f, 0.28f, 0.28f, 0.29f);
	colors[ImGuiCol_TableRowBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
	colors[ImGuiCol_TableRowBgAlt] = ImVec4(1.00f, 1.00f, 1.00f, 0.06f);
	colors[ImGuiCol_FrameBg] = ImVec4(0.05f, 0.05f, 0.05f, 0.54f);
	colors[ImGuiCol_CheckMark] = ImVec4(0.33f, 0.67f, 0.86f, 1.00f);
	colors[ImGuiCol_Border] = ImVec4(0.19f, 0.19f, 0.19f, 0.29f);
	colors[ImGuiCol_TitleBg] = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);
	colors[ImGuiCol_TabHovered] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
	colors[ImGuiCol_TabActive] = ImVec4(0.20f, 0.20f, 0.20f, 0.36f);
	colors[ImGuiCol_TabUnfocused] = ImVec4(0.00f, 0.00f, 0.00f, 0.52f);
	colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
	colors[ImGuiCol_TitleBgActive] = ImVec4(0.06f, 0.06f, 0.06f, 1.00f);
	colors[ImGuiCol_Button] = ImVec4(0.05f, 0.05f, 0.05f, 0.54f);
	colors[ImGuiCol_ButtonHovered] = ImVec4(0.19f, 0.19f, 0.19f, 0.54f);
	colors[ImGuiCol_ButtonActive] = ImVec4(0.20f, 0.22f, 0.23f, 1.00f);
	colors[ImGuiCol_Header] = ImVec4(0.00f, 0.00f, 0.00f, 0.52f);
	colors[ImGuiCol_HeaderHovered] = ImVec4(0.00f, 0.00f, 0.00f, 0.36f);
	colors[ImGuiCol_PopupBg] = ImVec4(0.19f, 0.19f, 0.19f, 0.92f);
	colors[ImGuiCol_PlotLines] = ImVec4(1.00f, 0.00f, 0.00f, 1.00f);
	colors[ImGuiCol_PlotLinesHovered] = ImVec4(1.00f, 0.00f, 0.00f, 1.00f);
	colors[ImGuiCol_PlotHistogram] = ImVec4(1.00f, 0.00f, 0.00f, 1.00f);
	colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.00f, 0.00f, 0.00f, 1.00f);
}

void RedTheme()
{
	ImVec4* colors = ImGui::GetStyle().Colors;

	colors[ImGuiCol_ChildBg] = ImVec4(0.12f, 0.02f, 0.02f, 0.95f);
	colors[ImGuiCol_BorderShadow] = ImVec4(0.15f, 0.00f, 0.00f, 0.24f);
	colors[ImGuiCol_FrameBgHovered] = ImVec4(0.35f, 0.05f, 0.05f, 0.54f);
	colors[ImGuiCol_FrameBgActive] = ImVec4(0.45f, 0.08f, 0.08f, 1.00f);
	colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.10f, 0.00f, 0.00f, 1.00f);
	colors[ImGuiCol_ScrollbarBg] = ImVec4(0.15f, 0.02f, 0.02f, 0.54f);
	colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.50f, 0.10f, 0.10f, 0.54f);
	colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.65f, 0.15f, 0.15f, 0.54f);
	colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.80f, 0.20f, 0.20f, 0.54f);
	colors[ImGuiCol_SliderGrab] = ImVec4(0.50f, 0.10f, 0.10f, 0.54f);
	colors[ImGuiCol_SliderGrabActive] = ImVec4(0.80f, 0.20f, 0.20f, 0.54f);
	colors[ImGuiCol_HeaderActive] = ImVec4(0.40f, 0.10f, 0.10f, 0.33f);
	colors[ImGuiCol_Separator] = ImVec4(0.50f, 0.10f, 0.10f, 0.29f);
	colors[ImGuiCol_SeparatorHovered] = ImVec4(0.70f, 0.15f, 0.15f, 0.29f);
	colors[ImGuiCol_SeparatorActive] = ImVec4(0.85f, 0.20f, 0.20f, 1.00f);
	colors[ImGuiCol_ResizeGrip] = ImVec4(0.50f, 0.10f, 0.10f, 0.29f);
	colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.70f, 0.15f, 0.15f, 0.29f);
	colors[ImGuiCol_ResizeGripActive] = ImVec4(0.85f, 0.20f, 0.20f, 1.00f);
	colors[ImGuiCol_Tab] = ImVec4(0.20f, 0.02f, 0.02f, 0.52f);
	colors[ImGuiCol_DragDropTarget] = ImVec4(0.90f, 0.30f, 0.30f, 1.00f);
	colors[ImGuiCol_NavHighlight] = ImVec4(0.80f, 0.10f, 0.10f, 1.00f);
	colors[ImGuiCol_NavWindowingHighlight] = ImVec4(0.80f, 0.10f, 0.10f, 0.70f);
	colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.20f, 0.02f, 0.02f, 0.20f);
	colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.20f, 0.02f, 0.02f, 0.35f);

	colors[ImGuiCol_WindowBg] = ImVec4(0.20f, 0.03f, 0.03f, 1.00f);
	colors[ImGuiCol_MenuBarBg] = ImVec4(0.30f, 0.05f, 0.05f, 1.00f);
	colors[ImGuiCol_Text] = ImVec4(1.00f, 0.85f, 0.85f, 1.00f);
	colors[ImGuiCol_TextDisabled] = ImVec4(0.60f, 0.20f, 0.20f, 1.00f);
	colors[ImGuiCol_TextSelectedBg] = ImVec4(0.45f, 0.08f, 0.08f, 1.00f);
	colors[ImGuiCol_TableHeaderBg] = ImVec4(0.20f, 0.02f, 0.02f, 0.52f);
	colors[ImGuiCol_TableBorderStrong] = ImVec4(0.35f, 0.05f, 0.05f, 0.52f);
	colors[ImGuiCol_TableBorderLight] = ImVec4(0.50f, 0.10f, 0.10f, 0.29f);
	colors[ImGuiCol_TableRowBg] = ImVec4(0.15f, 0.02f, 0.02f, 0.00f);
	colors[ImGuiCol_TableRowBgAlt] = ImVec4(0.35f, 0.05f, 0.05f, 0.06f);
	colors[ImGuiCol_FrameBg] = ImVec4(0.30f, 0.05f, 0.05f, 0.54f);
	colors[ImGuiCol_CheckMark] = ImVec4(0.90f, 0.30f, 0.30f, 1.00f);
	colors[ImGuiCol_Border] = ImVec4(0.50f, 0.10f, 0.10f, 0.29f);
	colors[ImGuiCol_TitleBg] = ImVec4(0.20f, 0.02f, 0.02f, 1.00f);
	colors[ImGuiCol_TabHovered] = ImVec4(0.45f, 0.08f, 0.08f, 1.00f);
	colors[ImGuiCol_TabActive] = ImVec4(0.60f, 0.12f, 0.12f, 0.36f);
	colors[ImGuiCol_TabUnfocused] = ImVec4(0.20f, 0.02f, 0.02f, 0.52f);
	colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.35f, 0.05f, 0.05f, 1.00f);
	colors[ImGuiCol_TitleBgActive] = ImVec4(0.25f, 0.03f, 0.03f, 1.00f);
	colors[ImGuiCol_Button] = ImVec4(0.30f, 0.05f, 0.05f, 0.54f);
	colors[ImGuiCol_ButtonHovered] = ImVec4(0.45f, 0.08f, 0.08f, 0.54f);
	colors[ImGuiCol_ButtonActive] = ImVec4(0.60f, 0.12f, 0.12f, 1.00f);
	colors[ImGuiCol_Header] = ImVec4(0.20f, 0.02f, 0.02f, 0.52f);
	colors[ImGuiCol_HeaderHovered] = ImVec4(0.35f, 0.08f, 0.08f, 0.36f);
	colors[ImGuiCol_PopupBg] = ImVec4(0.45f, 0.08f, 0.08f, 0.92f);
	colors[ImGuiCol_PlotLines] = ImVec4(1.00f, 0.25f, 0.25f, 1.00f);
	colors[ImGuiCol_PlotLinesHovered] = ImVec4(1.00f, 0.40f, 0.40f, 1.00f);
	colors[ImGuiCol_PlotHistogram] = ImVec4(1.00f, 0.25f, 0.25f, 1.00f);
	colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.00f, 0.40f, 0.40f, 1.00f);

}
 
void RandomizeImGuiTheme()
{
	ImGuiStyle& style = ImGui::GetStyle();
	ImVec4* colors = style.Colors;

	float hueShift = (rand() % 100) / 100.0f * 0.20f - 0.10f;
	auto ShiftHue = [&](ImVec4 c)
		{
			float h, s, v;
			ImGui::ColorConvertRGBtoHSV(c.x, c.y, c.z, h, s, v);
			h = fmodf(h + hueShift + 1.0f, 1.0f);
			ImGui::ColorConvertHSVtoRGB(h, s, v, c.x, c.y, c.z);
			return c;
		};

	for (int i = 0; i < ImGuiCol_COUNT; i++)
		colors[i] = ShiftHue(colors[i]);
}

void ImGui_InitializeStyle()
{
	ImGuiIO& io = ImGui::GetIO(); (void)io;

	ImFontConfig config;
	config.FontDataOwnedByAtlas = false;

	// se7kills
	io.Fonts->AddFontFromMemoryTTF(IconsFont, sizeof(IconsFont), 16.f, &config, io.Fonts->GetGlyphRangesCyrillic());

	ImVec4* colors = ImGui::GetStyle().Colors;
	
	ImGuiStyle& style = ImGui::GetStyle();
 	style.WindowPadding = ImVec2(8.00f, 8.00f);
	style.FramePadding = ImVec2(5.00f, 2.00f);
	style.CellPadding = ImVec2(6.00f, 6.00f);
	style.ItemSpacing = ImVec2(6.00f, 6.00f);
	style.ItemInnerSpacing = ImVec2(6.00f, 6.00f);
	style.TouchExtraPadding = ImVec2(0.00f, 0.00f);
	style.IndentSpacing = 25;
	style.ScrollbarSize = 15;
	style.GrabMinSize = 10;
	style.WindowBorderSize = 1;
	style.ChildBorderSize = 1;
	style.PopupBorderSize = 1;
	style.FrameBorderSize = 1;
	style.TabBorderSize = 1;
	style.WindowRounding = 7;
	style.ChildRounding = 4;
	style.FrameRounding = 3;
	style.PopupRounding = 4;
	style.ScrollbarRounding = 9;
	style.GrabRounding = 3;
	style.LogSliderDeadzone = 4;
	style.TabRounding = 4;
	
	RedTheme();
}

// Log Console
const ImVec4 getLogColor_new(char* text)
{
	if (text == nullptr || xr_strlen(text) == 0)
		return ImVec4(RGBAColor(230, 230, 230, 255));

	xr_string TextEx = text;
	TextEx = TextEx.RemoveWhitespaces();
	size_t Pos = TextEx.find('|');

	while (Pos != xr_string::npos)
	{
		TextEx.erase(Pos, 1);
		Pos = TextEx.find('|');
	}

	char Word = TextEx[0];

	switch (Word)
	{
	case '[': return ImVec4(RGBAColor(136, 81, 255, 255));
	case '~': return ImVec4(RGBAColor(248, 248, 49, 255));
	case '!': return ImVec4(RGBAColor(204, 102, 102, 255));
	case '@': return ImVec4(RGBAColor(125, 125, 241, 255));
	case '#': return ImVec4(RGBAColor(0, 222, 205, 155));
	case '%': return ImVec4(RGBAColor(202, 85, 219, 155));
	case '$': return ImVec4(RGBAColor(172, 172, 255, 255));
	case '*': return ImVec4(RGBAColor(248, 248, 49, 255));
	case '^': return ImVec4(RGBAColor(100, 246, 121, 255));
	case '&': return ImVec4(RGBAColor(255, 255, 0, 255));
	case '-': return ImVec4(RGBAColor(0, 255, 0, 255));
	case '+': return ImVec4(RGBAColor(84, 255, 255, 255));
	case '=': return ImVec4(RGBAColor(205, 205, 105, 255));
	case '/': return ImVec4(RGBAColor(146, 146, 252, 255));
	}

	return ImVec4(RGBAColor(230, 230, 230, 255));
}

extern XRCORE_API xrCriticalSection logCS;

void GetChanges(xr_vector<shared_str>& str)
{
	logCS.lock();

	// Дорого богато но как иначе (вставки идут и удаления !)
	auto sVec = *LogFile; 
	for (auto& s : sVec)
		str.push_back(s);
	logCS.unlock();
}

void ClearLogFiles()
{
	logCS.lock();
	LogFile->clear();
	logCS.unlock();
} 
 