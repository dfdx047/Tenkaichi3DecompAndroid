struct OptionsCategory {
    const char *title[3];
    const char *help[3];
    int firstTab;
};

static const OptionsCategory kOptionsCategories[] = {
    {{"Imagen", "Display", "Imagem"}, {"Ajusta la resolución, la fluidez y los efectos de combate.", "Adjust resolution, frame pacing, and battle effects.", "Ajuste a resolução, a fluidez e os efeitos de batalha."}, 0},
    {{"Sonido", "Audio", "Áudio"}, {"Ajusta los volúmenes, la música del menú y el chat de voz.", "Adjust volumes, menu music, and voice chat.", "Ajuste os volumes, a música do menu e o chat de voz."}, 2},
    {{"Controles", "Controls", "Controles"}, {"Configura el teclado y los mandos de ambos jugadores.", "Configure the keyboard and controllers for both players.", "Configure o teclado e os controles dos dois jogadores."}, 4},
    {{"Interfaz", "Interface", "Interface"}, {"Personaliza el HUD, los indicadores y el idioma.", "Customize the HUD, indicators, and language.", "Personalize o HUD, os indicadores e o idioma."}, 3},
    {{"En línea", "Online", "Online"}, {"Configura el chat de texto y la vista de espectador.", "Configure text chat and the spectator view.", "Configure o chat de texto e a visão de espectador."}, 7},
    {{"Sistema", "System", "Sistema"}, {"Administra mods, utilidades y actualizaciones.", "Manage mods, utilities, and updates.", "Gerencie mods, utilitários e atualizações."}, 9},
};

static constexpr ImU32 kOptionsPaper = IM_COL32(246,241,217,255);
static constexpr ImU32 kOptionsInk = IM_COL32(24,29,38,255);

static float options_dev_motion(Uint64 since) {
    const float t = ImClamp((float)(SDL_GetTicks()-since)/230.f,0.f,1.f);
    return 1.f-(1.f-t)*(1.f-t)*(1.f-t);
}

static void options_dev_backdrop(ImVec2 size, float divider) {
    const float t = options_dev_motion(sOptionsOpened);
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilledMultiColor(ImVec2(0,0),size,IM_COL32(9,16,28,(int)(183*t)),
        IM_COL32(21,29,45,(int)(211*t)),IM_COL32(12,20,35,(int)(246*t)),IM_COL32(8,15,27,(int)(194*t)));
    // The diagonal follows the section index and leaves the live stage visible behind it.
    const float edge = divider*t;
    const ImVec2 rail[] = {ImVec2(0,0), ImVec2(edge,0), ImVec2(edge-size.y*.065f,size.y), ImVec2(0,size.y)};
    draw->AddConvexPolyFilled(rail,4,IM_COL32(7,15,27,(int)(206*t)));
    draw->AddLine(rail[1],rail[2],options_accent((int)(65*t)),2);
}

static void options_dev_step(int step) {
    const int count = IM_ARRAYSIZE(kOptionsCategories);
    const int next = (sOptionsCategory+step+count)%count;
    options_category(next,padPage[next]);
}

static void options_dev_index(float scale) {
    const int language = f1_language();
    ImGui::PushFont(sFontBold, 37*scale);
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kOptionsPaper), "%s", f1_text("Settings"));
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0,23*scale));

    const float row = 48*scale;
    const float width = ImGui::GetContentRegionAvail().x - 6*scale;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImGui::PushFont(sFontBold, 25*scale);
    for (int i=0;i<IM_ARRAYSIZE(kOptionsCategories);++i) {
        ImGui::PushID(i);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const bool pressed = ImGui::InvisibleButton("options-section",ImVec2(width,row),ImGuiButtonFlags_EnableNav);
        const bool selected = i == sOptionsCategory;
        const bool hot = ImGui::IsItemHovered() || ImGui::IsItemFocused();
        if (selected || hot) {
            const float sweep = selected ? options_dev_motion(sOptionsChanged) : 1.f;
            const float end = at.x + width*(.89f+.11f*sweep);
            const ImVec2 marker[] = {ImVec2(at.x,at.y+3*scale),ImVec2(end,at.y+3*scale),
                ImVec2(end-20*scale,at.y+row-3*scale),ImVec2(at.x,at.y+row-3*scale)};
            draw->AddConvexPolyFilled(marker,4,selected ? (padUsing&&!padIndex?options_accent(100):options_accent()) : IM_COL32(245,241,217,45));
        }
        const char *label = kOptionsCategories[i].title[language];
        draw->AddText(ImVec2(at.x+14*scale,at.y+(row-ImGui::GetFontSize())*.5f),selected && !(padUsing&&!padIndex) ? kOptionsInk : kOptionsPaper,label);
        ImGui::PopID();
        if (pressed) options_category(i,padPage[i]);
        if (selected && padUsing && padIndex) {
            ImGui::SetScrollHereY(.5f);
            draw->AddText(ImVec2(at.x+width-39*scale,at.y+(row-ImGui::GetFontSize())*.5f),kOptionsInk,">");
        }
    }
    ImGui::PopFont();

    ImGui::Dummy(ImVec2(0,11*scale));
    if (padUsing) {
        ImGui::PushFont(sFontBold,19*scale);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(options_accent()),"%s",
            controls_text("NAVEGACIÓN","NAVIGATION","NAVEGAÇÃO"));
        ImGui::TextWrapped("%s", controls_text("Cruceta o palanca izq.","D-pad or left stick","Direcional ou analógico esq."));
        if (!padIndex) {
            ImGui::Spacing();
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(options_accent()),"%s",
                controls_text("DESPLAZAR","SCROLL","ROLAR"));
            ImGui::TextWrapped("%s",controls_text("Palanca derecha","Right stick","Analógico direito"));
        }
        ImGui::PopFont();
        return;
    }
    if (ImGui::Button(PortInput_XboxGlyphs(0)?"<  LB###options-prev":"<  L1###options-prev")) options_dev_step(-1);
    ImGui::SameLine();
    if (ImGui::Button(PortInput_XboxGlyphs(0)?"RB  >###options-next":"R1  >###options-next")) options_dev_step(1);
}

static void options_dev_page_links(float scale) {
    const char *const labels[] = {"Video", "Effects", "Audio", "UI", "Controls", "Cheats", "Misc", "Online", "Spectator", "Mods", "Tech", "Updates"};
    const int language = f1_language();
    const char *heading = kOptionsCategories[sOptionsCategory].title[language];
    ImGui::PushFont(sFontBold, 46*scale);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+18*scale*(1-options_dev_motion(sOptionsChanged)));
    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kOptionsPaper), "%s", heading);
    ImGui::PopFont();

    int count = 0;
    for (int category : kOptionsTabCategory) count += category == sOptionsCategory;
    if (count < 2) return;

    ImGui::PushFont(sFontBold, 19*scale);
    bool first = true;
    for (int i=0;i<IM_ARRAYSIZE(labels);++i) {
        if (kOptionsTabCategory[i] != sOptionsCategory) continue;
        const char *label = f1_text(labels[i]);
        const ImVec2 button(ImGui::CalcTextSize(label).x+20*scale,32*scale);
        if (!first && ImGui::GetItemRectMax().x+button.x+ImGui::GetStyle().ItemSpacing.x < ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x)
            ImGui::SameLine();
        first = false;
        ImGui::PushID(i);
        if (ImGui::Button(label,button) && sTab != i) {
            sTab = i;
            sOptionsChanged = SDL_GetTicks();
            options_sound(0);
        }
        if (sTab == i) {
            const ImVec2 lo = ImGui::GetItemRectMin(), hi = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddLine(ImVec2(lo.x,hi.y),hi,options_accent(),3*scale);
        }
        ImGui::PopID();
    }
    ImGui::PopFont();
}

static void options_dev_help(float scale) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float cut = 17*scale;
    const float height = 36*scale;
    const ImVec2 shape[] = {ImVec2(at.x+cut,at.y),ImVec2(at.x+width,at.y),
        ImVec2(at.x+width-cut,at.y+height),ImVec2(at.x,at.y+height)};
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddConvexPolyFilled(shape,4,kOptionsPaper);
    const char *help = kOptionsCategories[sOptionsCategory].help[f1_language()];
    ImGui::PushFont(sFontBold, 18*scale);
    const float textWidth = ImGui::CalcTextSize(help).x;
    const float fontSize = ImGui::GetFontSize()*ImMin(1.f,(width-45*scale)/ImMax(1.f,textWidth));
    draw->AddText(ImGui::GetFont(),fontSize,ImVec2(at.x+28*scale,at.y+(height-fontSize)*.5f),kOptionsInk,help);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(width,height));
}

// The rail owns up/down until the player enters a page. Once inside,
// Dear ImGui handles native sliders, popups, text fields and scrolling.
static void options_pad_update(bool &open) {
    ImGuiContext &g=*GImGui;
    if(ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1) ||
       ImGui::IsKeyPressed(ImGuiKey_Tab) || ImGui::IsKeyPressed(ImGuiKey_DownArrow) ||
       ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
        padUsing=false;
        padIndex=false;
        padEnter=false;
    }
    if (padBlocked || sCapKind || sPadHold || sQuit || g.OpenPopupStack.Size || ImGui::IsAnyItemActive()) return;
    auto pressed=[](ImGuiKey key){return ImGui::IsKeyPressed(key,false);};
    bool up=ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp,true);
    bool down=ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown,true);
    bool enter=pressed(ImGuiKey_GamepadFaceDown);
    bool right=pressed(ImGuiKey_GamepadDpadRight);
    bool back=pressed(ImGuiKey_GamepadFaceRight);
    int step=int(pressed(ImGuiKey_GamepadR1))-int(pressed(ImGuiKey_GamepadL1));
    int page=int(pressed(ImGuiKey_GamepadR2))-int(pressed(ImGuiKey_GamepadL2));
    if(up||down||right||enter||back||page||step||pressed(ImGuiKey_GamepadDpadLeft)) padUsing=true;
    if(!padUsing) return;
    if (padIndex || step || page || back) {
        ImGui::NavMoveRequestCancel();
        g.NavActivateId=g.NavActivateDownId=g.NavActivatePressedId=0;
        g.NavNextActivateId=0;
    }
    if(back) {
        if(padIndex) {open=false;return;}
        padIndex=true;padEnter=false;options_sound(2);
    } else if (step || (padIndex && up!=down)) {
        const int n=IM_ARRAYSIZE(kOptionsCategories);
        const int target=(sOptionsCategory+n+(step?step:(down?1:-1)))%n;
        options_category(target,padPage[target]);
        padEnter=!padIndex;
    } else if(page) {
        const int n=IM_ARRAYSIZE(kOptionsTabCategory);
        int i=sTab;
        do { i=(i+n+page)%n; } while(kOptionsTabCategory[i]!=sOptionsCategory);
        if(i!=sTab) {
            sTab=i;sOptionsChanged=SDL_GetTicks();options_sound(0);
            padIndex=false;padEnter=true;
        }
    } else if (padIndex && (right || enter)) {
        padIndex=false;padEnter=true;options_sound(1);
    }
    if(padIndex) {
        ImGui::SetNavCursorVisible(false);
        g.NavId=0;
    } else ImGui::SetNavCursorVisible(true);
}

static void options_pad_legend(float scale) {
    bool xbox=PortInput_XboxGlyphs(0);
    const char *buttons[]={xbox?"LB RB":"L1 R1",xbox?"LT RT":"L2 R2",xbox?"A":"X",xbox?"B":"O"};
    const char *texts[]={controls_text("Sección","Section","Seção"),controls_text("Pestaña","Tab","Aba"),
        padIndex?controls_text("Entrar","Enter","Entrar"):controls_text("Elegir","Select","Escolher"),
        padIndex?controls_text("Cerrar","Close","Fechar"):controls_text("Volver","Back","Voltar")};
    float reserve=sOptionsCategory==5?ImGui::CalcTextSize(f1_text("Exit game")).x+44*scale:0;
    float space=ImMax(1.f,ImGui::GetContentRegionAvail().x-reserve);
    ImGui::PushFont(sFontBold,19*scale);
    float total=0;
    for(int i=0;i<4;i++) total+=ImGui::CalcTextSize(buttons[i]).x+ImGui::CalcTextSize(texts[i]).x+44*scale;
    const float zoom=ImMin(1.f,space/total);
    const float size=ImGui::GetFontSize()*zoom;
    auto *draw=ImGui::GetWindowDrawList();
    const ImVec2 pos=ImGui::GetCursorScreenPos();
    float x=pos.x, y=pos.y+ImGui::GetFrameHeight()*.5f-size*.5f;
    for(int i=0;i<4;i++) {
        const float wide=ImGui::CalcTextSize(buttons[i]).x*zoom+17*scale*zoom;
        draw->AddRectFilled(ImVec2(x,y-3*scale),ImVec2(x+wide,y+size+3*scale),
            i<2?IM_COL32(58,85,110,255):options_accent(),6*scale);
        draw->AddText(ImGui::GetFont(),size,ImVec2(x+8*scale*zoom,y),i<2?kOptionsPaper:kOptionsInk,buttons[i]);
        x+=wide+7*scale*zoom;
        draw->AddText(ImGui::GetFont(),size,ImVec2(x,y),kOptionsPaper,texts[i]);
        x+=(ImGui::CalcTextSize(texts[i]).x+20*scale)*zoom;
    }
    ImGui::Dummy(ImVec2(total*zoom,ImGui::GetFrameHeight()));
    ImGui::PopFont();
}
