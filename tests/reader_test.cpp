// SPDX-License-Identifier: GPL-3.0-only
// Feeds the reader the events its static analysis expects and checks the speech.
// The sequences are deduced from the game's files, not recorded from the running game.
#include <cstdio>

#include "reader.h"
#include "screens.h"

using namespace mka;

static int failed = 0;
static std::vector<std::wstring> said;

static std::string narrow(const std::wstring& s) { return {s.begin(), s.end()}; }
static void expect(const char* test, std::vector<std::wstring> wanted) {
    const bool ok = said == wanted;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", test);
    if (!ok) {
        ++failed;
        for (const auto& s : said) std::printf("       said   %s\n", narrow(s).c_str());
        for (const auto& s : wanted) std::printf("       wanted %s\n", narrow(s).c_str());
    }
    said.clear();
}

struct Game {
    Reader reader{[](const std::wstring& text, bool interrupt) { said.push_back((interrupt ? L"! " : L"") + text); }};
    uint32_t now = 1000;
    uintptr_t id = 0;
    std::string name;
    void open(uintptr_t movie, const char* movie_name) { id = movie; name = movie_name; reader.movie_opened(movie, name); }
    void use(uintptr_t movie, const char* movie_name) { id = movie; name = movie_name; }
    void text(const std::string& path, const wchar_t* value) { reader.text_set(id, name, "_root." + path, value, now); }
    void label(const std::string& clip, const char* value) { reader.label_played(id, name, clip.empty() ? "_root" : "_root." + clip, value, now); }
    void image(const std::string& clip, const char* value) { reader.image_set(id, name, "_root." + clip, value); }
    void call(const std::string& path, const char* argument = "") { reader.function_called(id, name, "_root." + path, argument, now); }
    void wait(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 15) { now += 15; reader.tick(now); } }
};

static const std::wstring kStopped = L"(stop)";

int main() {
    const std::string menu = "mainMenuShift.mainMenu.", line = menu + "menuLines.lineItem";
    {
        Game g;
        g.open(1, "Asset/ui_s_ListMenu.gfx");
        g.text(menu + "menuLines.parentText.parentText.Text", L"KONQUER");
        const wchar_t* items[] = {L"STORY", L"TOWERS OF TIME", L"KRYPT"};
        for (int i = 0; i < 3; ++i) {
            g.text(line + std::to_string(i) + ".menuItem.lockedState.centerJust.text", items[i]);
            g.text(line + std::to_string(i) + ".menuItem.lockedState.centerJust2.text", items[i]);
        }
        g.label(menu + "menuLines", "Lines3");
        g.label(menu + "menuLines.parentText", "BuildOn");
        g.label(line + "0.menuItem", "GainFocus");
        g.label(line + "0.menuItem.leftFocus.posAlign", "GainFocus");
        g.label("bottomLeftMsg", "BuildOn");
        g.text("bottomLeftMsg.message.text", L"Play the story.");
        g.wait(600);
        expect("menu opens", {L"! KONQUER, STORY, Play the story. 1 of 3"});
        g.label(line + "0.menuItem", "LoseFocus");
        g.label(line + "1.menuItem", "GainFocus");
        g.label(line + "1.menuItem.newIndicator", "On");
        g.text("bottomLeftMsg.message.text", L"Climb the towers.");
        g.wait(600);
        expect("next item, new", {L"! TOWERS OF TIME, new, Climb the towers. 2 of 3"});
        g.label(line + "1.menuItem", "LoseFocus");
        g.label(line + "2.menuItem", "GainFocus");
        g.label(line + "2.menuItem.lockedState", "Locked");
        g.wait(30);
        g.label(line + "2.menuItem", "LoseFocus");
        g.label(line + "0.menuItem", "GainFocus");
        g.wait(300);
        expect("fast movement says only the last item", {L"! STORY, 1 of 3"});
        g.reader.speech_button(true, g.now); g.wait(100); g.reader.speech_button(false, g.now);
        expect("speech button repeats", {L"! STORY, 1 of 3"});
        g.label(line + "0.menuItem", "LoseFocus");
        g.label(line + "2.menuItem", "GainFocus");
        g.wait(300);
        expect("locked item", {L"! KRYPT, locked, 3 of 3"});
        g.label("PauseMenuWalletMain", "BuildOn");
        g.text("PauseMenuWalletMain.PauseMenuWalletText.text", L"[Koin] 12,000");
        expect("wallet text alone is silent", {});
        if (g.reader.currency() != L"12,000 Koins") { ++failed; std::printf("FAIL currency: %s\n", narrow(g.reader.currency()).c_str()); }
    }
    {
        Game g;
        g.open(1, "ui_c_MsgBox");
        g.reader.token_learned(L"Confirm", L"A");
        g.reader.token_learned(L"Cancel", L"vk1B_INT");
        const std::string nav = "msgBoxAnim.backing.buttons.navigationGroup.option";
        g.label("msgBoxAnim.backing.titleTextVis.textVis", "On");
        g.text("msgBoxAnim.backing.titleTextVis.textVis.title.text", L"Quit");
        g.text("msgBoxAnim.mainText.messaging", L"Are you sure?");
        g.text(nav + "LeftButton", L"[Confirm]");
        g.text(nav + "Left", L"Yes");
        g.text(nav + "RightButton", L"[Cancel]");
        g.text(nav + "Right", L"No");
        g.label("msgBoxAnim", "BuildOn");
        g.wait(400);
        expect("message box with its buttons", {L"! Quit, Are you sure? Yes: A, No: Escape"});
        g.label("msgBoxAnim", "BuildOff");
        g.wait(1000);
        g.label("msgBoxAnim", "BuildOn");
        g.wait(400);
        expect("same box again", {L"! Quit, Are you sure? Yes: A, No: Escape"});
        g.text("msgBoxAnim.mainText.messaging", L"Are you sure? 9");
        g.wait(400);
        g.text("msgBoxAnim.mainText.messaging", L"Are you sure? 8");
        g.wait(400);
        expect("a countdown in a box is said once", {L"! Quit, Are you sure? 9, Yes: A, No: Escape"});
    }
    {
        Game g;
        g.open(1, "ui_s_QlocOptions");
        const std::string cell = "BaseOptionsScreenHalf.Elements.GridSelectInterface.Cell_";
        g.label("BaseOptionsScreenHalf", "BuildOn");
        g.label("BaseOptionsScreenHalf.Elements.GridSelectInterface", "Cells7");
        for (int i = 0; i < 3; ++i) {
            g.text(cell + std::to_string(i) + ".FocusElement.FocusText.option.Text", (L"OPTION " + std::to_wstring(i)).c_str());
            g.label(cell + std::to_string(i) + ".FocusElement.FocusText", "Off");
            g.label(cell + std::to_string(i) + ".FocusElement.ToggleInterface", "On");
            g.text(cell + std::to_string(i) + ".FocusElement.ToggleInterface.option.MeterLabel.Text", (L"OPTION " + std::to_wstring(i)).c_str());
            g.text(cell + std::to_string(i) + ".FocusElement.ToggleInterface.option.ToggleElement.ValueText", L"Off");
        }
        g.label(cell + "1", "GainFocus");
        g.wait(300);
        expect("option with value", {L"! OPTION 1, Off, 2 of 7"});
        g.text(cell + "1.FocusElement.ToggleInterface.option.ToggleElement.ValueText", L"On");
        g.wait(300);
        expect("only the new value", {L"! On"});
    }
    {
        Game g;
        g.open(1, "ui_ps_CharGrid");
        const std::string grid = "playerSelectPos.playerSelectGrid.";
        g.label("playerSelectPos.playerSelectGrid", "BuildOn");
        g.text(grid + "P1module.charNameState.nameText.textSize.Text", L"SCORPION");
        g.label(grid + "cells.Cell_3.Cell.highlightP1", "GainFocus");
        g.wait(300);
        expect("fighter select", {L"! Player 1, SCORPION"});
        g.text(grid + "P1module.charNameState.nameText.textSize.Text", L"RAIDEN");
        g.wait(300);
        expect("next fighter", {L"! RAIDEN"});
        g.text(grid + "P2module.charNameState.nameText.textSize.Text", L"BARAKA");
        g.wait(300);
        expect("other player's fighter", {L"! Player 2, BARAKA"});
        const std::string option = grid + "P1module.optionBox.option";
        g.label(grid + "P1module.optionBox", "BuildOn");
        for (int i = 0; i < 2; ++i) g.text(option + std::to_string(i) + ".optionLine.text", i ? L"TOURNAMENT" : L"KUSTOM");
        g.label(option + "1", "GainFocus");
        g.wait(300);
        expect("option box", {L"! TOURNAMENT, 2 of 2"});
    }
    {
        Game g;
        g.open(1, "ui_ps_ArenaSelect");
        g.label("", "BuildOn");
        g.label("grid.p1ArenaName", "BuildOn");
        g.text("grid.p1ArenaName.arenaName.Text", L"DEAD WOODS");
        g.wait(300);
        expect("arena", {L"! Player 1, DEAD WOODS"});
    }
    // The fight.
    {
        Game g;
        g.reader.set_position_source([] { return std::wstring(L"Opponent right, close"); });
        g.reader.set_sides(true, false);
        g.open(1, "ui_i_HUD_Health");
        g.text("HUDBase.top.timerVis.timer.text", L"90");
        g.text("HUDBase.top.timerVis.timer.text", L"89");
        g.open(2, "ui_i_HUD_SuperMeter");
        g.label("", "Left");
        for (const char* half : {"offenseFillSec", "defenseFillSec"}) for (int i = 0; i < 2; ++i) g.label("vis.gauge." + std::string(half) + std::to_string(i), "Empty");
        g.wait(500);
        g.label("vis.gauge.offenseFillSec0", "Full");
        g.wait(500);
        expect("a meter fills up", {L"Offensive 1"});
        g.label("vis.gauge.offenseFillSec0", "Empty");
        g.wait(500);
        expect("a meter that was used is silent", {});
        g.label("vis.gauge.defenseFillSec0", "Full");
        g.label("vis.gauge.defenseFillSec1", "Full");
        g.wait(500);
        expect("the other meter", {L"Defensive 2"});
        g.reader.set_health(0.75f, 0.4f);
        g.wait(30);
        g.reader.speech_button(true, g.now); g.wait(100); g.reader.speech_button(false, g.now);
        expect("speech button in a fight", {L"! Opponent right, close. You 75 percent, Opponent 40 percent, Meter offensive 0 defensive 2, Time 89"});
        g.use(1, "ui_i_HUD_Health");
        g.label("HUDBase.top.leftPlayer.superMove", "default");
        g.label("HUDBase.top.leftPlayer.superMove", "Start");
        g.label("HUDBase.top.leftPlayer.superMove", "Loop");
        expect("Fatal Blow, once", {L"Fatal Blow ready"});
        g.label("HUDBase.top.rightPlayer.superMove", "Start");
        expect("the opponent's Fatal Blow", {L"Opponent Fatal Blow ready"});
        g.reader.speech_button(true, g.now); g.wait(100); g.reader.speech_button(false, g.now);
        expect("speech button: Fatal Blow", {L"! Opponent right, close. You 75 percent, Fatal Blow ready, Opponent 40 percent, Fatal Blow ready, Meter offensive 0 defensive 2, Time 89"});
        g.label("HUDBase.top.leftPlayer.superMove", "CoolDown");
        g.label("HUDBase.top.leftPlayer.superMove", "Loop");
        expect("Fatal Blow back after a miss", {L"Fatal Blow ready"});
        g.label("finishHimMasked.finishHim.finishType", "Her");
        g.label("finishHimMasked.finishHim", "BuildOn");
        g.wait(400);
        expect("finish her", {L"! Finish her"});
        g.text("HUDBase.interactableLeft.buildOnButton.button.text", L"[RTRIG]");
        g.label("HUDBase.interactableLeft.transitionIconFlip.transitionIconVis", "On");
        expect("interactive object", {L"Interact, Right Trigger"});
        g.label("finishHimMasked.brutality", "BruteBuildOn");
        g.text("finishHimMasked.brutality.winsTextAnim.winsText.winsCenterText.Text", L"BRUTALITY");
        g.label("finishHimMasked.brutality.winsTextAnim", "BuildOn");
        g.wait(400);
        expect("brutality: drawn, and who won", {L"Brutality", L"BRUTALITY"});

        g.open(3, "ui_i_HUD_General");
        const auto combo = [&](const char* side, const wchar_t* hits, const wchar_t* damage) {
            const std::string counter = std::string("sideMessages.") + side + "ComboCounter";
            g.label(counter, "Start");
            g.text(counter + ".hitAmountVis.hitAmount.leftText.Text", hits);
            g.text(counter + ".damageAmountVis.damageAmount.leftText.Text", damage);
            g.wait(100);
            g.label(counter, "Finish");
        };
        g.reader.contact(1, 0.05f, false, g.now);
        combo("left", L"5 HITS", L"21.30% DAMAGE");
        expect("own combo", {L"5 HITS, 21.30% DAMAGE"});
        g.reader.contact(0, 0.05f, false, g.now);
        combo("left", L"3", L"12");
        expect("combo of the opponent, whatever its place", {L"Opponent 3 hits, 12 damage"});
        g.wait(3000);
        combo("right", L"4 HITS", L"");
        expect("combo of nobody known", {L"Combo, 4 HITS"});
        g.label("sideMessages.rightNotification", "BuildOn");
        g.label("sideMessages.rightNotification.notificationStyle", "BuildOn");
        g.label("sideMessages.rightNotification.notificationStyle.notification", "BuildOn");
        g.text("sideMessages.rightNotification.notificationStyle.notification.rightTitleText.text", L"FIRST HIT");
        g.wait(400);
        expect("opponent's message", {L"Opponent: FIRST HIT"});
        g.label("attractLogo", "BuildOn");
        g.text("centerMessage.msg.text", L"FIGHT");
        g.wait(400);
        expect("the fight behind the title screen is silent", {});
    }
    {
        Game g;
        g.reader.set_sides(true, false);
        g.open(1, "ui_i_EndOfMatch");
        for (const char* clip : {"ScreenVis", "ScreenVis.PlayersVis.Player_0", "ScreenVis.PlayersVis.Player_0.PlayerWindow.PerformancePanel"}) g.label(clip, "BuildOn");
        const std::string grid = "ScreenVis.PlayersVis.Player_0.PlayerWindow.PerformancePanel.Grid.";
        const std::vector<std::pair<const char*, const wchar_t*>> cells = {{"Header_0", L"PERFORMANCE"}, {"Header_1", L"COUNT"}, {"Header_2", L"KOINS"}, {"RowTitle_0", L"FATALITY"}, {"Grid_0_0", L"1"},
            {"Grid_1_0", L"500"}, {"RowTitle_1", L"WINS"}, {"Grid_0_1", L"1"}, {"Grid_1_1", L"500"}, {"FooterTitle", L"TOTAL"}, {"Footer_1", L"1,000"}};
        for (const auto& [cell, value] : cells) g.text(grid + cell + ".text", value);
        g.wait(500);
        expect("results row by row", {L"You: PERFORMANCE, FATALITY: COUNT 1, KOINS 500, WINS: COUNT 1, KOINS 500, TOTAL: KOINS 1,000"});
    }
    {
        Game g;
        g.open(1, "ui_i_UniversalUnlock");
        g.label("unlockBacking", "BuildOn");
        g.text("unlockBacking.largeHeader.Text", L"REWARD");
        g.label("CardArrayVis", "BuildOn");
        g.label("CardArrayVis.rewardCard0", "BuildOn");
        g.text("CardArrayVis.rewardCard0.RewardName", L"Pale Rider");
        g.wait(500);
        expect("reward", {L"! REWARD, Pale Rider"});
    }
    {
        Game g;
        g.open(1, "ui_i_movelist");
        const std::string base = "MoveListBaseLayer.Elements.", row = base + "GridSelectInterface.Cell_", data = base + "FrameDataLayer.";
        g.label("MoveListBaseLayer", "BuildOn");
        g.label(base + "GridSelectInterface", "Cells3");
        g.label(row + "0.FocusElement", "Centered"); g.text(row + "0.FocusElement.FocusText2.Text", L"SPECIAL MOVES");
        g.label(row + "1.FocusElement", "Normal"); g.text(row + "1.FocusElement.MoveNameLabel.TextFocus.Text", L"Spear"); g.text(row + "1.FocusElement.FocusText1.Text", L"[Away],[Towards],X");
        g.label(row + "2.FocusElement", "Bullet"); g.text(row + "2.FocusElement.MoveNameLabel.TextFocus.Text", L"old text");
        g.text(row + "2.FocusElement.BulletIndentedText.IndentedLabel.Text", L"Amplify"); g.text(row + "2.FocusElement.BulletIndentedInput.IndentedLabel.Text", L"R1");
        g.label(row + "1", "GainFocus");
        g.label(data + "moveData.moveTypeImage", "Medium");
        g.text(data + "Cell_0.Text0.Text", L"START-UP"); g.text(data + "Cell_0.Text1.Text", L"9");
        g.text(data + "Cell_1.Text0.Text", L"BLOCK ADV"); g.text(data + "Cell_1.Text1.Text", L"-12");
        g.wait(900);
        expect("move list: heading, move, data", {L"! SPECIAL MOVES, Spear, Away, Toward, X, 2 of 3", L"Medium, START-UP 9, BLOCK ADV minus 12"});
        g.label(row + "1", "LoseFocus");
        g.label(row + "2", "GainFocus");
        g.wait(200);
        expect("move list: a variant with its move, no left-overs", {L"! Spear, Amplify, R1, 3 of 3"});
        g.wait(600);
        said.clear();
        // The cases that were heard and corrected in Injustice 2.
        g.label(base + "GridSelectInterface", "Cells5");
        g.label(row + "3.FocusElement", "Centered"); g.text(row + "3.FocusElement.FocusText2.Text", L"AIR ATTACKS");
        g.label(row + "4.FocusElement", "Normal"); g.text(row + "4.FocusElement.MoveNameLabel.TextFocus.Text", L"Jump Kick"); g.text(row + "4.FocusElement.FocusText1.Text", L"[Up][+][FP]");
        g.label(row + "2", "LoseFocus"); g.label(row + "4", "GainFocus");
        g.label(data + "frameToggle", "AugmentData"); g.text(data + "frameToggle.modTypeText.text", L"Fire"); g.text(data + "frameToggle.modTypeDesc.text", L"Burns for a while.");
        g.wait(1000);
        expect("move list: next heading, damage type", {L"! AIR ATTACKS, Jump Kick, Up plus Square, 5 of 5", L"Medium, START-UP 9, BLOCK ADV minus 12, Fire, Burns for a while."});
        g.label(data + "frameToggle", "FrameData");
        g.text(row + "4.FocusElement.BulletIndentedText.IndentedLabel.Text", L"Cancel"); g.text(row + "4.FocusElement.BulletIndentedInput.IndentedLabel.Text", L"[FK]"); g.label(row + "4.FocusElement", "Bullet");
        g.wait(1000);
        expect("move list: scrolled, no text of the move before", {L"! Cancel, Cross, 5 of 5", L"Medium, START-UP 9, BLOCK ADV minus 12"});
        g.text(base + "taggedText.Text", L"Tagged 1/10"); g.label(row + "4.FocusElement.favStar", "BuildOn");
        g.wait(1000);
        expect("move list: tagging", {L"Tagged 1/10"});
    }
    {
        Game g;
        g.open(1, "ui_i_movelist");
        const std::string base = "MoveListBaseLayer.Elements.", cells = base + "GridSelectInterface.Cell_", tabs = base + "PageNavLayer.NavigationInterfaceLayer.Cell_";
        g.label("MoveListBaseLayer", "BuildOn");
        for (int i = 0; i < 2; ++i) { g.label(tabs + std::to_string(i), "Show"); g.text(tabs + std::to_string(i) + ".FocusElement.FocusText0.Text", i ? L"KOMBO ATTACKS" : L"BASIC ATTACKS"); }
        g.reader.function_called(1, "ui_i_movelist", "_root." + base + "bar.Meter.SnapScrollBar", "(0 , 40 )", g.now);
        g.label(base + "bar", "On");
        for (int i = 0; i < 12; ++i) { g.label(cells + std::to_string(i) + ".FocusElement", "Normal"); g.label(cells + std::to_string(i), "Show"); g.text(cells + std::to_string(i) + ".FocusElement.MoveNameLabel.TextFocus.Text", (L"Move " + std::to_wstring(i + 1)).c_str()); }
        g.label(cells + "0", "GainFocus"); g.label(tabs + "0", "GainFocus");
        g.wait(2000);
        expect("move list: kind first, whole length", {L"! BASIC ATTACKS, 1 of 2, Move 1, 1 of 30"});
        g.open(2, "ui_i_movelist");
        const std::string list = "QuickMoveListBaseLayer.Elements.QuickMovesLeftLayer.";
        g.text(list + "Header", L"MOVE HIGHLIGHTS");
        for (int i = 0; i < 2; ++i) { const std::string own = list + "Cell_" + std::to_string(i) + ".FocusElement"; g.label(own, "Normal"); g.text(own + ".FocusText0.Text", i ? L"Teleport" : L"Spear"); g.text(own + ".FocusText1.Text", i ? L"[BP]" : L"[FP]"); }
        g.label("QuickMoveListBaseLayer", "BuildOn");
        g.wait(600);
        expect("pause: move highlights", {L"MOVE HIGHLIGHTS, Spear, Square, Teleport, Triangle"});
    }
    // Tutorials.
    {
        Game g;
        g.reader.set_button_hints(false);
        g.open(1, "ui_i_Tutorial");
        g.label("PromptVis", "BuildOn");
        g.label("PromptVis.descriptionVis", "BuildOn");
        g.label("PromptVis.title", "BuildOn");
        g.text("PromptVis.title.text", L"BLOCKING");
        g.text("PromptVis.descriptionVis.description.descriptionText", L"Hold R2 to block.");
        g.wait(500);
        expect("lesson: instruction", {L"! BLOCKING, Hold R2 to block."});
        const std::string quest = "QuestTrackerVis.QuestTracker.quest";
        g.label("QuestTrackerVis", "BuildOn");
        g.label("QuestTrackerVis.QuestTracker", "Quests2");
        for (int i = 0; i < 3; ++i) { g.text(quest + std::to_string(i) + ".summary.color.Text", i == 0 ? L"Block high" : i == 1 ? L"Block low" : L"left over"); if (i < 2) g.label(quest + std::to_string(i), "BuildOn"); g.label(quest + std::to_string(i) + ".summary", "Incomplete"); }
        g.wait(500);
        expect("lesson: tasks", {L"Block high, not complete, Block low, not complete"});
        g.label(quest + "0.summary", "Complete");
        expect("lesson: a task is done", {L"Block high, complete, 1 of 2"});
        g.reader.lesson_command(Reader::LessonMove::Next);
        g.reader.lesson_command(Reader::LessonMove::Next);
        expect("lesson: piece by piece", {L"! BLOCKING, Hold R2 to block., 1 of 3", L"! Block high, complete, 2 of 3"});
    }
    {
        Game g;
        g.open(1, "ui_i_TutorialWindows");
        g.label("Screen", "On");
        g.label("Screen.Grid.gridPos", "Two");
        g.text("Screen.Grid.gridPos.Meter_0.Button.Text", L"[X]");
        g.text("Screen.Grid.gridPos.Meter_1.Button.Text", L"[Down],[Towards],[X]");
        g.wait(500);
        expect("combo: the steps", {L"2 steps: 1, X. 2, Down, Toward, X"});
        g.label("Screen.Grid.gridPos.Meter_0.TextStateVis", "Success");
        g.text("Screen.Grid.gridPos.Meter_0.TextStateVis.hitText.Text", L"HIT");
        g.wait(60);
        g.label("Screen.Grid.gridPos.Meter_1.TextStateVis", "Failure");
        g.text("Screen.Grid.gridPos.Meter_1.TextStateVis.hitText.Text", L"TIMED OUT");
        g.wait(60);
        expect("combo: which step failed", {L"! 1 HIT", L"! 2 TIMED OUT: Down, Toward, X"});
    }
    {
        Game g;
        g.open(1, "ui_s_StoryQTE");
        g.label("", "BuildOn");
        for (const char* side : {"left", "right"}) g.label(std::string("baseScreen.") + side + "PlayerNameTransitions", "BuildOn");
        g.text("baseScreen.leftPlayerNameTransitions.leftPlayerName.Text", L"SUB-ZERO");
        g.text("baseScreen.rightPlayerNameTransitions.rightPlayerName.Text", L"SCORPION");
        g.wait(400);
        expect("story: choice between two fighters", {L"! Left: SUB-ZERO, Right: SCORPION"});
        g.label("baseScreen.stick.fill", "RightGrow");
        g.label("baseScreen.rightPlayerNameTransitions", "BlinkOut");
        expect("story: the stick and the choice", {L"! SCORPION", L"! SCORPION, chosen"});
    }
    {
        Game g;
        g.open(1, "ui_o_Leaderboards");
        const std::string board = "Leaderboard.", row = board + "RowGridNav.Row_2";
        g.label("", "BuildOn");
        g.text(board + "ColumnGridNav.Column_1.Title.Text", L"WINS");
        g.text(row + ".RowType.RankText.Text", L"5");
        g.text(row + ".RowType.PlayerModule.gamertag.gamertagText.text", L"Someone");
        g.text(row + ".RowType.RowText_0.Text", L"34");
        g.label(row, "GainFocus");
        g.wait(300);
        expect("leaderboard row with its headings", {L"! 5, Someone, WINS 34"});
    }
    {
        Game g;
        g.open(1, "ui_s_QlocControllerConfig");
        const std::string cell = "BaseScreenWrapper.BaseScreen_Menu.Elements.LineItem_0", key = cell + ".FocusElement.InputGrid.InputGridItem_";
        g.label("BaseScreenWrapper", "Menu");
        g.label("BaseScreenWrapper.BaseScreen_Menu.Elements", "BuildOn");
        g.text(cell + ".FocusElement.PrimaryText.Text", L"KEYS");
        for (int i = 0; i < 2; ++i) { g.text(key + std::to_string(i) + ".ActionText.Text", i ? L"Back Punch" : L"Front Punch"); g.text(key + std::to_string(i) + ".IconText.Text", i ? L"Y" : L"X"); }
        g.label(cell, "GainFocus");
        g.wait(300);
        expect("a line of keys says its name", {L"! KEYS"});
        g.label(key + "1", "GainFocus");
        g.wait(300);
        expect("a key inside the line", {L"! Back Punch: Y, 2 of 2"});
    }
    {  // presets and their buttons, as in the first log; the editing as the program does it
        Game g;
        g.open(1, "ui_s_QlocControllerConfig");
        const std::string list = "BaseScreenWrapper.BaseScreen_Menu.Elements.", preset = list + "LineItem_1", grid = list + "LineItem_10", key = grid + ".FocusElement.InputGrid.InputGridItem_";
        const std::string value = preset + ".FocusElement.ToggleInterface.ToggleElement.ValueSmallContainer.ValueText";
        g.label("BaseScreenWrapper", "Menu"); g.label("BaseScreenWrapper.BaseScreen_Menu.Elements", "BuildOn");
        g.text(list + "LineItem_0.FocusElement.PrimaryText.Text", L"INPUT DEVICE");
        g.text(preset + ".FocusElement.PrimaryText.Text", L"PRESET 1"); g.label(preset + ".FocusElement.ToggleInterface", "On"); g.text(value, L"EQUIPPED");
        g.text(grid + ".FocusElement.PrimaryText.Text", L"Press [PS4_Select] to edit custom preset"); g.text(grid + ".FocusElement.SecondaryText.Text", L"Press [BK] to exit edit mode");
        const wchar_t* actions[] = {L"FRONT PUNCH", L"BACK PUNCH", L"THROW"};
        const wchar_t* pads[] = {L"[!FP]", L"[!BP]", L"[!PS4_L1]"};
        for (int i = 0; i < 3; ++i) { g.text(key + std::to_string(i) + ".IconText.Text", L"!["); g.text(key + std::to_string(i) + ".ActionText.Text", actions[i]); g.text(key + std::to_string(i) + ".IconText.Text", pads[i]); }
        g.label(preset, "GainFocus");
        g.wait(400);
        expect("a preset with its buttons", {L"! PRESET 1, EQUIPPED, 2 of 2, FRONT PUNCH: Square, BACK PUNCH: Triangle, THROW: L1", L"Press Select to edit custom preset"});
        g.text(preset + ".FocusElement.PrimaryText.Text", L"CUSTOM"); g.text(value, L"[FK] EQUIP"); g.text(key + "0.IconText.Text", L"[!X360_FP]");
        g.wait(400);
        expect("another preset", {L"! CUSTOM, Cross EQUIP, FRONT PUNCH: X, BACK PUNCH: Triangle, THROW: L1"});
        g.text(grid + ".FocusElement.PrimaryText.Text", L"EDITING"); g.label(preset, "LoseFocus"); g.label(key + "0", "GainFocus");
        g.wait(400);
        expect("editing begins", {L"! FRONT PUNCH: X, Press Circle to exit edit mode, 1 of 3", L"EDITING"});
        g.text(key + "2.IconText.Text", L"!["); g.text(key + "0.IconText.Text", L"[!PS4_L1]");
        g.wait(400);
        expect("a new button, and the action that lost it", {L"! FRONT PUNCH: L1, THROW: not assigned"});
        g.label(key + "0", "LoseFocus"); g.label(key + "1", "GainFocus");
        g.wait(400);
        expect("the next action", {L"! BACK PUNCH: Triangle, 2 of 3"});
    }
    // Round timer.
    {
        Game g;
        g.open(1, "ui_i_HUD_Health");
        const auto time = [&](int value) { g.text("HUDBase.top.timerVis.timer.text", std::to_wstring(value).c_str()); g.wait(30); };
        for (int t = 90; t >= 0; --t) time(t);
        expect("round timer: a normal fight is silent", {});
        g.open(2, "ui_i_HUD_Health");
        for (int t = 40; t >= 0; --t) time(t);
        expect("round timer: a short limit", {L"Half time, 20 seconds", L"10 seconds", L"5 seconds", L"3", L"2", L"1"});
        time(40); time(12); time(22);
        expect("round timer: time picked up", {L"Time added, 22 seconds"});
    }
    // Practice.
    {
        Game g;
        g.open(1, "ui_i_PracticeHUD");
        g.label("BaseScreen", "BuildOn");
        g.label("BaseScreen.Elements.DamageBase", "On");
        g.reader.contact(0, 0.05f, false, g.now);
        g.text("BaseScreen.Elements.DamageBase.Damage.Cell0.HitText.text", L"MID");
        g.reader.contact(1, 0.05f, true, g.now);
        g.text("BaseScreen.Elements.DamageBase.Damage.Cell1.HitText.text", L"LOW");
        expect("practice: attack levels", {L"Opponent's MID", L"LOW, blocked"});
        g.label("BaseScreen.Elements.frameDataLeft", "On");
        for (int i = 1; i <= 2; ++i) { const std::string cell = "BaseScreen.Elements.frameDataLeft.frameData.Cell_" + std::to_string(i); g.text(cell + ".Text0.Text", i == 1 ? L"START-UP" : L"BLOCK ADV"); g.text(cell + ".Text1.Text", i == 1 ? L"8" : L"-4"); }
        g.wait(500);
        expect("practice: frame data once", {L"START-UP 8, BLOCK ADV minus 4"});
    }
    {
        Game g;
        g.reader.set_single_hits(true);
        g.reader.contact(1, 0.066f, false, g.now);
        g.wait(1500);
        expect("single hit", {L"Hit, 6.6 percent"});
        g.reader.contact(1, 0.066f, false, g.now); g.wait(300); g.reader.contact(1, 0.066f, false, g.now);
        g.wait(1500);
        expect("single hit: a combo is left to the combo counter", {});
    }
    {
        Game g;
        g.open(1, "ui_s_LegalDocumentViewer");
        g.label("LegalDocViewer", "BuildOn");
        g.label("LegalDocViewer.TextWindow", "text");
        g.text("LegalDocViewer.TextWindow.AgreementText.Text", L"LICENSE. All of it.");
        g.wait(700);
        expect("licence", {L"LICENSE. All of it."});
    }
    // The small gaps that were fixed in Injustice 2, looked for here.
    {
        Game g;
        g.open(1, "ui_s_TowersWorld");
        g.label("ScreenVis", "BuildOn");
        const std::string portal = "ScreenVis.Screen.PortalsGrid.Portal_", timer = portal + "2.PortalTimer.PortalTimerTextLeft.text";
        for (int i = 1; i < 3; ++i) {
            const std::string p = portal + std::to_string(i);
            g.label(p + ".PortalType.PortalTitle", "BuildOn");
            g.text(p + ".PortalType.PortalTitle.PortalTitleText.text", i == 1 ? L"DAILY TOWERS" : L"ELDER TOWER");
            g.label(p + ".PortalTimer", "DifficultyTimer");
            g.text(p + ".PortalTimer.PortalTimerTextLeft.text", L"01:00:00");
        }
        g.label(portal + "2.PortalTimer.difficulty", "difficulty4");
        g.label(portal + "2", "GainFocus");
        for (int i = 0; i < 20; ++i) { g.text(timer, (L"00:59:" + std::to_wstring(40 - i)).c_str()); g.wait(30); }
        expect("portal: difficulty from the picture, not held up by its timer", {L"! ELDER TOWER, 00:59:39, difficulty 4 of 5, 2 of 2"});
        for (int i = 0; i < 5; ++i) { g.text(timer, (L"00:59:" + std::to_wstring(20 - i)).c_str()); g.wait(1000); }
        expect("portal: the timer is not counted aloud", {});
    }
    {
        Game g;
        g.open(1, "ui_s_TowersMain");
        g.label("ScreenVis", "BuildOn");
        const std::string list = "ScreenVis.Screen.TowerObjectivesMain.TowerObjectives.RewardsState";
        g.label("ScreenVis.Screen.TowerObjectivesMain", "BuildOn");
        g.label(list, "Collapsed");
        g.label(list + ".RewardsExpanded", "Rwrd_2");
        for (int i = 0; i < 2; ++i) g.text(list + ".RewardsExpanded.RewardItem_" + std::to_string(i) + ".TowerRewardDescription.text", i == 0 ? L"500 Koins" : L"Mask");
        g.wait(800);
        said.clear();
        for (int visit = 0; visit < 2; ++visit) {
            g.label(list, "To_Expanded");
            g.wait(800);
            expect("tower rewards opened with a button: at once, every time", {L"! 500 Koins, Mask"});
            g.label(list, "To_Collapsed");
            g.wait(800);
            said.clear();
        }
    }
    {
        Game g;
        g.open(1, "ui_s_Abilities");
        g.label("SideVis_P1", "BuildOn");
        const std::string ability = "SideVis_P1.SideMain.AbilitiesList.Ability_";
        for (int i = 1; i < 3; ++i) {
            g.text(ability + std::to_string(i) + ".FocusElement.LockState.Title.Text", i == 1 ? L"Demon Slam" : L"Burning Spear");
            g.label(ability + std::to_string(i) + ".FocusElement.SlotCost", i == 1 ? "SlotCost1" : "SlotCost2");
        }
        g.label(ability + "2.FocusElement.EquippedState", "On");
        g.label(ability + "2", "GainFocus");
        g.wait(400);
        expect("ability: its cost in slots is a picture", {L"! Burning Spear, equipped, 2 slots, 2 of 2"});
    }
    {
        Game g;
        g.open(1, "ui_s_StorePopup");
        g.label("", "BuildOn");
        g.label("base.store", "BuildOn");
        g.call("base.store.info.body.setText", "A mask, for Scorpion.,A mask, for Scorpion.");
        g.wait(600);
        bool once = !said.empty();
        for (const auto& line : said) once = once && line.find(L"Scorpion.,") == std::wstring::npos && line.find(L"Scorpion., A") == std::wstring::npos;
        if (!once) { ++failed; std::printf("FAIL store text said twice or not at all\n"); for (const auto& line : said) std::printf("       said   %s\n", narrow(line).c_str()); }
        said.clear();
    }
    {
        Game g;
        g.open(1, "ui_s_TowersLadderProgress");
        const std::string consumable = "ScreenVis.Screen.PlayerPanelMain.PlayerPanel.ConsumablesMain";
        (void)consumable;
        g.open(2, "ui_o_HubDetails");
        for (const char* clip : {"", "seriesDetailsVis"}) g.label(clip, "BuildOn");
        const std::string streak = "seriesDetailsVis.seriesPanel.streakInfo";
        g.label(streak, "Bonus");
        g.text(streak + ".TitleStreakCurrent.text", L"CURRENT STREAK");
        g.text(streak + ".CurrentStreakValue.text", L"3");
        g.wait(600);
        expect("Kombat League: streak", {L"CURRENT STREAK, 3"});
        g.label("seriesDetailsVis", "BuildOff");
        g.wait(600);
        g.label("seriesDetailsVis", "BuildOn");
        g.wait(600);
        expect("a page that comes back reads all its lines", {L"CURRENT STREAK, 3"});
    }
    {  // story: the game writes these without moving any clip that the hooks see, except the label of a title card
        Game g;
        g.open(1, "ui_s_ChapterTitles");
        g.text("ChapterTitle.num.text", L"1");
        g.text("ChapterTitle.title.text", L"NEXT OF KIN");
        g.wait(600);
        expect("chapter title", {L"1, NEXT OF KIN"});
        g.label("TitleCardPos", "Left");
        g.text("TitleCardPos.TitleCard_Left.title.text", L"Shang Tsung's Island");
        g.wait(600);
        expect("title card", {L"Shang Tsung's Island"});
        g.label("TitleCardPos", "ForcedSubtitle");
        g.text("TitleCardPos.TitleCard_Subtitle.title.text", L"Years later");
        g.wait(600);
        expect("another title card", {L"Years later"});
        g.text("loadingText.anim.text", L"PLEASE WAIT");
        g.wait(600);
        expect("story: prepared, not shown yet", {});
        for (int i = 0; i < 2; ++i) {
            g.label("loadingText", "Show");
            g.wait(600);
            expect("story: please wait after a skipped scene", {L"PLEASE WAIT"});
        }
    }
    {  // found with tests/group_sweep.cpp and by looking into the shared parts
        Game g;
        g.open(1, "ui_i_KombatLeagueResults");
        g.text("rankUp_P1.RankUpVis.rankText.text", L"RANK UP");
        g.label("rankUp_P1", "Trigger"); g.label("rankUp_P1.RankUpVis", "Trigger");
        g.wait(600);
        expect("rank up", {L"RANK UP"});
        g.open(2, "ui_s_Abilities");
        g.label("SideVis_P1", "BuildOn");
        const std::string warning = "SideVis_P1.SideMain.ActiveAbility.Warning";
        g.text(warning + ".msg.text", L"Not enough slots");
        for (int i = 0; i < 2; ++i) { g.label(warning, "Trigger"); g.wait(600); expect("a warning, at every try", {L"! Not enough slots"}); }
        g.open(3, "ui_o_ChatLobbyPlayers");
        for (const char* clip : {"BaseElementInterface", "BaseElementInterface.Elements.PlayerListInterfaceElement"}) g.label(clip, "BuildOn");
        const std::string cell = "BaseElementInterface.Elements.PlayerListInterfaceElement.PlayerListContainerElement.PlayerListGridSelectElement.Cell_0", card = cell + ".FocusElement.PlayerModuleElement";
        g.text(card + ".levelDiamond.playerLevel.centerText.text", L"42"); g.text(card + ".gamertag.gamertagText.text", L"Somebody");
        g.label(cell, "GainFocus");
        g.wait(600);
        expect("a player's level after the name", {L"! Somebody, level 42"});
        g.open(4, "ui_i_HUD_General");
        g.label("VictoryVis.endUI.wins.winGraphic.fatality", "BuildOn");
        expect("fatality is drawn", {L"Fatality"});
    }
    {  // from the first log of the game (2026-12-19)
        Game g;
        g.open(1, "ui_s_MainMenuModules"); g.open(2, "ui_s_MainMenuWorld");
        const wchar_t* names[] = {L"KONQUER", L"FIGHT", L"KUSTOMIZE", L"LEARN"};
        for (int i = 0; i < 4; ++i) g.text("cardPage.cardName" + std::to_string(i) + ".cardTextLocked.cardText.Text", names[i]);
        g.label("cardPage.card0", "GainFocus"); g.label("cardPage.cardName0", "GainFocus");
        g.use(1, "ui_s_MainMenuModules");
        g.label("DescTextVis", "On"); g.text("DescTextVis.text.Text", L"Play Story Mode");
        g.wait(300);
        expect("main menu: description before the place", {L"! KONQUER, Play Story Mode, 1 of 4"});
    }
    {  // Kustomize: filled long before it opens
        Game g;
        g.open(1, "ui_s_GearTabs");
        const std::string slot = "Screen.TabsContainer.Tab_0.Tab.Slot_0";
        g.text("Screen.HeaderVisParent.HeaderVis.Title_0.FocusElement.text", L"GEAR");
        g.label("Screen.HeaderVisParent.HeaderVis.Title_0", "GainFocus"); g.label(slot, "GainFocus");
        g.text(slot + ".FocusElement.AugmentSocketsVis.AugmentSocketsTitle.titleText", L"AUGMENT SOCKETS");
        g.wait(300);
        expect("closed gear page is silent", {});
        g.text(slot + ".FocusElement.ItemText.text", L"Pythius"); g.text(slot + ".FocusElement.SlotText.text", L"BATTLE GREAVES 2/30");
        g.text(slot + ".FocusElement.AugmentSocketsVis.Socket_0.SocketFocusSequence.AugmentTitle.text", L"EMPTY");
        g.label(slot + ".FocusElement.AugmentSocketsVis.Socket_1", "Locked");
        g.label("Screen.TabsContainer.Tab_0", "BuildOn"); g.label("", "BuildOn");
        g.wait(300);
        expect("gear page opens", {L"! GEAR, BATTLE GREAVES 2/30, Pythius, AUGMENT SOCKETS: EMPTY; locked"});
        g.open(2, "ui_s_GearLoadout");
        const std::string ring = "lodaoutPanel.loadoutModule.cardVis.cardPanner.cardList.card6";
        g.text(ring + ".slotNumber", L"I"); g.label(ring, "Focused"); g.label("lodaoutPanel.loadoutModule.cardVis", "BuildOn");
        g.text("lodaoutPanel.loadoutName", L"I. Hell Raiser"); g.label("", "BuildOn");
        g.wait(300);
        expect("variation", {L"! I. Hell Raiser"});
        g.text(ring + ".slotNumber", L""); g.text("lodaoutPanel.loadoutName", L"CREATE KUSTOM VARIATION");
        g.wait(300);
        expect("create a variation", {L"! CREATE KUSTOM VARIATION"});
    }
    {  // the second half of that log: towers, inventory, Kombat Kard
        Game g;
        g.open(1, "ui_s_TowersMain");
        const std::string info = "ScreenVis.Screen.TowerInfoMain.TowerInfo.";
        g.text(info + "OpponentsDifficultyCharacterMain.OpponentsLabel.text", L"OPPONENTS");
        g.label("ScreenVis", "BuildOn"); g.text("ScreenVis.Screen.MainTitle.titleText", L"KLASSIC");
        g.label("ScreenVis.Screen.TowerInfoMain", "BuildOn");
        g.label(info + "OpponentsDifficultyCharacterMain", "OpponentsDifficulty");
        g.text(info + "TowerName.text", L"ENDLESS"); g.text(info + "TowerDescription.text", L"Defeat them.");
        g.text(info + "OpponentsDifficultyCharacterMain.OpponentsText.text", L"\u221E");
        g.wait(400);
        expect("a tower in one line", {L"! KLASSIC, ENDLESS, Defeat them. OPPONENTS: unlimited"});
        const std::string bag = "ScreenVis.Screen.InventoryWalletModuleVis.InventoryModuleMain.InventoryModule.InventoryModuleMain.";
        g.label("ScreenVis.Screen.InventoryWalletModuleVis", "On"); g.label("ScreenVis.Screen.InventoryWalletModuleVis.InventoryModuleMain.InventoryModule", "On"); g.label(bag.substr(0, bag.size() - 1), "TowerInventory"); g.label("ScreenVis.Screen.InventoryWalletModuleVis.InventoryModuleMain", "BuildOn"); g.label(bag + "InventoryPreview", "Show");
        g.text(bag + "InventoryGrid.Item_0.InventoryItemCount.ItemCountText.text", L"x3"); g.text(bag + "InventoryGrid.Item_1.InventoryItemCount.ItemCountText.text", L"x5");
        g.label(bag + "InventoryGrid.Item_1", "GainFocus");
        g.text(bag + "InventoryPreview.PreviewItemName.text", L"Witch Hat"); g.text(bag + "InventoryPreview.PreviewItemDescription.text", L"A hat.");
        g.wait(400);
        expect("an inventory item in one line", {L"! Witch Hat, x5, A hat. 2 of 2"});
    }
    {
        Game g;
        g.open(1, "ui_s_KombatKardModule");
        const std::string goals = "module.questsVis.page.dailychallenges.", card = "module.kombatKardVis.page.kombatKard.grid.item0.";
        g.text(goals + "header.Text", L"[Daily]DAILY CHALLENGES");
        g.text(goals + "grid.goal0.focusElement.lineItem.descriptionText.Text", L"PERFORM 3 MERCIES"); g.text(goals + "grid.goal1.focusElement.lineItem.descriptionText.Text", L"WIN 3 MATCHES");
        g.label("", "BuildOn"); g.label(goals + "grid.goal0", "GainFocus"); g.label("module.questsVis", "BuildOn");
        g.wait(400);
        expect("challenges", {L"! PERFORM 3 MERCIES, 1 of 2", L"DAILY CHALLENGES"});
        g.text(card + "focusElement.title.Text", L"OVERVIEW"); g.text(card + "focusElement.title.ButtonPrompt.ButtonVis.Text", L"[A]");
        g.text(card + "detailsPanel.Title_0.Text", L"KOMBAT LEAGUE"); g.text(card + "detailsPanel.Title_1.Text", L"OVERALL STATS");
        g.text(card + "detailsPanel.Stat_0.QtyText", L"12"); g.text(card + "detailsPanel.Stat_0.TitleText", L"KOMBAT POINTS");
        g.text(card + "detailsPanel.Stat_2.QtyText", L"11:32"); g.text(card + "detailsPanel.Stat_2.TitleText", L"HOURS PLAYED");
        g.call("module.kombatKardVis.page.kombatKard.grid.item1.detailsPanel.CharGridVis.Scrollbar.Meter.SnapScrollBar", "0 , 18.9");
        g.label("module.kombatKardVis.page.kombatKard.grid.item0", "GainFocus");
        g.wait(400);
        expect("the closed page of the Kard is silent", {});
        g.label(goals + "grid.goal0", "LoseFocus"); g.label(goals + "grid.goal1", "GainFocus");
        g.wait(400);
        expect("and does not take the position away", {L"! WIN 3 MATCHES, 2 of 2"});
        g.label(goals + "grid.goal1", "LoseFocus"); g.label("module.questsVis", "BuildOff"); g.label("module.kombatKardVis", "BuildOn");
        g.wait(400);
        expect("figures after their headings", {L"! OVERVIEW, KOMBAT LEAGUE, KOMBAT POINTS: 12, OVERALL STATS, HOURS PLAYED: 11:32"});
    }
    for (const bool kustomize : {false, true}) {  // greyed-out fighters: only their picture tells
        Game g;
        g.open(1, kustomize ? "ui_ps_CharSelectGrid" : "ui_ps_CharGrid");
        const std::string cells = kustomize ? "gridVis.cells.Cell_" : "playerSelectPos.playerSelectGrid.cells.Cell_", pictures = "#MainlineManaged.UI.ui_ps_CharacterImages.cell_", file = ".tga";
        const std::string fighter = kustomize ? "playerInfo.p1Info.info.nameText" : "playerSelectPos.playerSelectGrid.P1module.charNameState.nameText.textSize.Text";
        g.label("", "BuildOn"); g.label(kustomize ? "gridVis" : "playerSelectPos.playerSelectGrid", "BuildOn"); g.label("playerInfo", "BuildOn"); g.label("playerInfo.p1Info", "BuildOn");
        g.image(cells + "0.Cell.cellImage", (pictures + "AAA" + file).c_str());
        g.image(cells + "1.Cell.cellImage", (pictures + "BBB_lock" + file).c_str());
        g.image(cells + "2.Cell.cellImage", (pictures + "CCC_cs" + file).c_str());
        g.label(cells + "0.Cell.highlightP1", "GainFocus"); g.text(fighter, L"RAIDEN");
        g.wait(600); said.clear();
        g.label(cells + "0.Cell.highlightP1", "LoseFocus"); g.label(cells + "1.Cell.highlightP1", "GainFocus"); g.text(fighter, L"SPAWN");
        if (kustomize) { g.label("purchaseMsgVis", "On"); g.text("purchaseMsgVis.purchaseMsg.purchaseMsg.Text", L"[X] BUY SPAWN"); }
        g.wait(600);
        expect("a fighter the player does not have", {kustomize ? L"! SPAWN, locked, X BUY SPAWN" : L"! SPAWN, locked"});
        if (kustomize) { g.label("purchaseMsgVis", "Off"); g.text("purchaseMsgVis.purchaseMsg.purchaseMsg.Text", L""); }
        g.label(cells + "1.Cell.highlightP1", "LoseFocus"); g.label(cells + "2.Cell.highlightP1", "GainFocus"); g.text(fighter, L"RAIN");
        g.wait(600);
        expect("one that is not out", {L"! RAIN, not available"});
        g.image(cells + "1.Cell.cellImage", (pictures + "BBB" + file).c_str());  // bought
        g.label(cells + "2.Cell.highlightP1", "LoseFocus"); g.label(cells + "1.Cell.highlightP1", "GainFocus"); g.text(fighter, L"SPAWN");
        g.wait(600);
        expect("bought in the meantime", {L"! SPAWN"});
    }
    {  // variations in fighter select, as in the log of 2026-12-19
        Game g;
        g.open(1, "ui_ps_CharGrid");
        const std::string module = "playerSelectPos.playerSelectGrid.P1module.", frame = module + "loadouts.loadoutFrame", name = frame + ".frameVis.LoadoutSelectButton.LoadoutNameText.text", box = module + "VariationSummaryPopup";
        g.label("playerSelectPos.playerSelectGrid", "BuildOn");
        g.text(module + "settingsIcon.callout.Text", L"[Y]"); g.text(module + "optionBox.panelHeader.headerText.Text", L"OPTIONS"); g.label(module + "settingsIcon", "BuildOn");
        g.text(module + "charNameState.nameText.textSize.Text", L"SPAWN"); g.wait(600); said.clear();
        const auto enter = [&](const char* label) { g.label(frame, label); g.label(module + "loadouts.loadoutSelect.cardVis", label); };
        g.text(frame + ".frameVis.titleText", L"CHOOSE VARIATION"); g.text(frame + ".frameVis.ExpandVariationPos.ExpandVariationCallout.buttonText", L"[Y]");
        g.label(module + "settingsIcon", "BuildOff"); enter("BuildOn"); g.text(name, L"<font color='#E8BC53'>I.</font> Hell Raiser");
        g.wait(600); expect("variations open", {L"! CHOOSE VARIATION, I. Hell Raiser, Y: variation details"});
        g.text(name, L"<font color='#E8BC53'>II.</font> Inner Demon"); g.wait(600);
        expect("the next variation", {L"! II. Inner Demon"});
        g.label(box, "BuildOn"); g.wait(600); said.clear();
        g.text(name, L"<font color='#E8BC53'>I.</font> Hell Raiser"); g.label(box + ".VariationSummaryMain.AbilityItem_0", "On");
        g.text(box + ".VariationSummaryMain.AbilityItem_0.AbilityNameText.text", L"Gun Blazing"); g.text(box + ".VariationSummaryMain.AbilityItem_0.AbilityButtonsText.text", L"[X]"); g.wait(600);
        expect("with its moves while the details are open", {L"! I. Hell Raiser, Gun Blazing: X"});
        enter("BuildOff"); g.label(box, "BuildOff"); g.label(module + "settingsIcon", "BuildOn"); g.wait(600);
        expect("back to the fighter", {L"! SPAWN, Y: OPTIONS"});
        g.label(module + "settingsIcon", "BuildOff"); enter("BuildOn"); g.wait(600);
        expect("the same variations again", {L"! CHOOSE VARIATION, I. Hell Raiser, Y: variation details"});
    }
    {  // the pages of the Kombat Kard
        Game g;
        g.open(1, "ui_s_KombatKardModule");
        const std::string grid = "module.kombatKardVis.page.kombatKard.grid.", chars = grid + "item1.detailsPanel.", list = grid + "item6.detailsPanel.DataVis.MRData.", medals = grid + "item7.detailsPanel.";
        g.label("", "BuildOn"); g.label("module.kombatKardVis", "BuildOn");
        for (int i : {1, 6, 7}) g.text(grid + "item" + std::to_string(i) + ".focusElement.title.Text", i == 1 ? L"ONLINE CHARACTER HISTORY" : i == 6 ? L"MATCH REPLAYS" : L"MEDALLIONS");
        g.text(chars + "CharGridVis.CharacterHeaderText", L"CHARACTER"); g.text(chars + "CharGridVis.WinLossHeaderText", L"ONLINE W/L"); g.text(chars + "CharGridVis.UsageHeaderText", L"ONLINE USAGE %");
        for (int i = 0; i < 2; ++i) {
            const std::string row = chars + "CharGridVis.CharGrid.Char_" + std::to_string(i) + ".LineItem.";
            g.text(row + "CharacterNameText", i ? L"RAIN" : L"SUB-ZERO"); g.text(row + "WinLossText", i ? L"0/0" : L"0/30"); g.text(row + "UsageText", i ? L"0.0%" : L"93.8%");
            g.image(row + "CharacterPortrait", i ? "x/cell_RAI" : "x/cell_SUB");
        }
        g.call(chars + "CharGridVis.Scrollbar.Meter.SnapScrollBar", "10 , 30"); g.label(chars + "CharGridVis.Scrollbar", "On");
        g.label(grid + "item1", "GainFocus"); g.wait(400);
        expect("histories: the page without the headings of its list", {L"! ONLINE CHARACTER HISTORY, 1 of 3"});
        g.label(chars + "CharGridVis.CharGrid.Char_0", "GainFocus"); g.wait(400);
        expect("histories: a fighter", {L"! SUB-ZERO, ONLINE W/L: 0/30, ONLINE USAGE %: 93.8%, 2 of 10"});
        const std::string box = chars + "ActiveStatsVis.StatsBox.";
        g.text(box + "GridTitle.Text", L"KOMBAT LEAGUE BREAKDOWN"); g.text(box + "Attacking.text", L"PLAYING AS SUB-ZERO"); g.text(box + "DamageRatioAttacking.HelperText", L"You haven't played as SUB-ZERO in Kombat League yet.");
        g.text(box + "Attacking_0.AttackTypeText", L"LOWS"); g.text(box + "Attacking_0.AttackValueText", L"0.0%"); g.label(box + "DamageRatioAttacking", "DamageOff");
        g.wait(400); expect("histories: the closed page is silent", {});
        g.label(chars + "ActiveStatsVis", "BuildOn"); g.wait(600);
        expect("histories: never played", {L"! KOMBAT LEAGUE BREAKDOWN, PLAYING AS SUB-ZERO, You haven't played as SUB-ZERO in Kombat League yet."});
        g.label(box + "DamageRatioAttacking", "DamageOn"); g.text(box + "DamageRatioAttacking.HelperText", L""); g.text(box + "Attacking.text", L"PLAYING AS RAIN"); g.text(box + "Attacking_0.AttackValueText", L"12.0%"); g.wait(600);
        expect("histories: the next fighter", {L"! KOMBAT LEAGUE BREAKDOWN, PLAYING AS RAIN, LOWS: 12.0%"});
        g.label(chars + "ActiveStatsVis", "BuildOff"); g.label(chars + "CharGridVis.CharGrid.Char_0", "LoseFocus"); g.label(grid + "item1", "LoseFocus");
        for (int i = 0; i < 2; ++i) {
            const std::string row = list + "Match_" + std::to_string(i) + ".FocusElement.";
            g.text(row + "ModeText", L"LOCAL FIGHT"); g.text(row + "DateText", i ? L"3.22.2024-10:04:42" : L"12.5.2024-16:03:05"); g.text(row + "ResultText", L"<font color='#336633'>WON</font>");
            g.image(row + "P1Portrait", "x/cell_SUB"); g.image(row + "P2Portrait", i ? "x/cell_unknown" : "x/cell_RAI");
        }
        g.text(list + "ModeHeaderText", L"MODE"); g.label(grid + "item6.detailsPanel.DataVis", "On"); g.label(grid + "item6", "GainFocus"); g.wait(400);
        expect("replays", {L"! MATCH REPLAYS, 2 of 3"});
        g.label(list + "Match_0", "GainFocus"); g.wait(400);
        expect("a replay", {L"! LOCAL FIGHT, SUB-ZERO versus RAIN, WON, 12.5.2024 16:03:05, 1 of 2"});
        g.label(list + "Match_0", "LoseFocus"); g.label(list + "Match_1", "GainFocus"); g.wait(400);
        expect("no guess at a fighter that was never named", {L"! LOCAL FIGHT, WON, 3.22.2024 10:04:42, 2 of 2"});
        g.text(list + "Match_1.FocusElement.DateText", L"3.21.2024-09:00:00"); g.wait(400);
        expect("the list scrolls under the cursor", {L"! LOCAL FIGHT, WON, 3.21.2024 09:00:00, 2 of 2"});
        g.label(list + "Match_1", "LoseFocus"); g.label(grid + "item6", "LoseFocus");
        g.text(medals + "Akkolade_0.AkkoladeVis.QtyText", L"190"); g.text(medals + "Akkolade_1.AkkoladeVis.QtyText", L"138");
        const auto medal = [&](const wchar_t* title, const wchar_t* about, const wchar_t* count) { g.text(medals + "ActiveAkkolade.TitleText", title); g.text(medals + "ActiveAkkolade.DescriptionText", about); g.text(medals + "ActiveAkkolade.QtyText", count); };
        g.label(medals + "Akkolade_0", "GainFocus"); medal(L"CRIPPLING KOMBO", L"Deal 200.", L"190");
        g.wait(400); expect("medallions: the closed page is silent", {});
        g.label(grid + "item7", "GainFocus"); g.wait(400);
        expect("medallions", {L"! MEDALLIONS, 3 of 3"});
        g.label(medals + "ActiveAkkolade", "Active"); g.wait(400);
        expect("the first medallion", {L"! CRIPPLING KOMBO, 190, Deal 200. 1 of 2"});
        g.label(medals + "Akkolade_0", "LoseFocus"); g.label(medals + "Akkolade_1", "GainFocus"); medal(L"GREATER KOMBO", L"Deal 300.", L"138"); g.wait(400);
        expect("the next medallion", {L"! GREATER KOMBO, 138, Deal 300. 2 of 2"});
    }
    {  // another player's Kombat Kard
        Game g;
        g.open(1, "ui_s_KombatKardPopup");
        const std::string item = "ScreenVis.KombatKard.grid.item0.";
        g.label("", "BuildOn"); g.text(item + "focusElement.title.Text", L"OVERVIEW"); g.text(item + "detailsPanel.Title_0.Text", L"KOMBAT LEAGUE");
        g.text(item + "detailsPanel.Stat_0.QtyText", L"0"); g.text(item + "detailsPanel.Stat_0.TitleText", L"KOMBAT POINTS");
        g.text("ScreenVis.KombatKard.grid.item7.detailsPanel.Akkolade_0.AkkoladeVis.QtyText", L"3.5k"); g.label("ScreenVis.KombatKard.grid.item7.detailsPanel.Akkolade_0", "GainFocus");
        g.label("ScreenVis.KombatKard.grid.item0", "GainFocus"); g.label("ScreenVis", "BuildOn"); g.wait(400);
        expect("another player's Kard", {L"! OVERVIEW, KOMBAT LEAGUE, KOMBAT POINTS: 0, 1 of 2"});
    }
    {  // the Krypt
        Game g;
        g.open(1, "ui_kr_HUD");
        const std::string place = "baseScreen.TimeLocationMain.TimeLocation.", shop = "baseScreen.KollectorStoreVis";
        g.label("baseScreen.TimeLocationMain", "BuildOn");
        g.text(place + "KryptLocationLabel.text", L"The Courtyard");
        for (int i = 0; i < 20; ++i) { g.text(place + "KryptCoordinatesLabel.text", (L"( " + std::to_wstring(i) + L" , 7 )").c_str()); g.wait(80); }
        expect("Krypt: the place, not the coordinates", {L"The Courtyard"});
        g.label(shop, "BuildOn");
        const std::string item = shop + ".KollectorStoreMain.ItemGrid.Item_";
        for (int i = 0; i < 2; ++i) g.text(item + std::to_string(i) + ".ItemName.text", i ? L"Mask" : L"Spear Skin");
        g.label(item + "1.NotEnoughResources", "On");
        g.label(item + "1", "GainFocus");
        for (int i = 0; i < 6; ++i) { g.text(place + "KryptCoordinatesLabel.text", (L"( " + std::to_wstring(i) + L" , 9 )").c_str()); g.wait(50); }
        expect("Kollector: not held up while the place is written", {L"! Mask, cannot afford, 2 of 2"});
        g.label("baseScreen.DeathScreenVis", "BuildOn");
        expect("Krypt: death is only a picture", {L"! You died"});
        g.open(2, "ui_kr_World");
        const std::string prompt = "Prompt_0";
        g.label(prompt + ".BasicPopupMsgMain", "Regular");
        g.text(prompt + ".BasicPopupMsgMain.msgText.Text", L"Open"); g.text(prompt + ".currencyText.Text", L"5,000"); g.text(prompt + ".ButtonHoldMeter.buttonText.Text", L"[A]");
        g.label(prompt + ".ButtonHoldMeter", "Normal"); g.label(prompt, "BuildOn");
        g.wait(600);
        expect("Krypt: prompt", {L"Open, A, 5,000"});
        g.label(prompt, "BuildOff"); g.wait(600);
        g.text(prompt + ".BasicPopupMsgMain.msgText.Text", L""); g.label(prompt + ".ButtonHoldMeter", "Locked"); g.label(prompt, "BuildOn");
        g.wait(600);
        expect("Krypt: too expensive, the game takes the action away", {L"A, 5,000, not enough"});
        g.label(prompt, "BuildOff"); g.wait(600);
        g.text(prompt + ".currencyText.Text", L""); g.text(prompt + ".ButtonHoldMeter.buttonText.Text", L"");
        g.text(prompt + ".BasicPopupMsgMain.msgText.Text", L"Locked"); g.label(prompt + ".ButtonHoldMeter", "Locked"); g.label(prompt, "BuildOn");
        g.wait(600);
        expect("Krypt: the game itself says locked", {L"Locked"});
        g.label(prompt, "BuildOff");
        g.text("Prompt_1.ButtonHoldMeter.buttonText.Text", L"[X]"); g.label("Prompt_1", "BuildOn");
        g.wait(600);
        expect("Krypt: spear prompt", {L"Spear, X"});
    }
    {  // practice: no round timer; the pause menu and the move list over it
        Game g;
        g.reader.set_stop([] { said.push_back(kStopped); });
        const auto state = [&](const char* test, bool wanted) { if (g.reader.is_fighting() != wanted) { ++failed; std::printf("FAIL %s\n", test); } else std::printf("ok   %s\n", test); };
        float x = 1000;
        const auto play = [&](bool running, float step, uint32_t ms) { for (uint32_t t = 0; t < ms; t += 15) { x += step; g.reader.set_round(running, x, 1300, g.now); g.wait(15); } };
        play(true, 1, 100); state("no fight without its display", false);
        g.open(1, "ui_s_ListMenu"); g.open(2, "ui_i_movelist"); g.open(3, "ui_i_HUD_Health");
        play(false, 0, 100); state("not before the round", false);
        play(true, 0, 100); state("practice is a fight, also while both stand still", true);
        g.use(1, "ui_s_ListMenu");
        g.label("screenFade", "BuildOn"); state("the pause menu opens", false);
        for (int i = 0; i < 2; ++i) g.text(line + std::to_string(i) + ".menuItem.lockedState.centerJust.text", i ? L"AI OPTIONS" : L"MOVE LIST");
        g.label(menu + "menuLines", "Lines2"); g.label(line + "0.menuItem", "GainFocus");
        play(true, 0, 400); state("still paused", false);
        expect("the pause menu", {L"! MOVE LIST, 1 of 2"});
        g.use(2, "ui_i_movelist"); g.label("MoveListBaseLayer", "BuildOn"); g.label("MoveListBaseLayer", "BuildOff");
        expect("leaving the move list stops it", {kStopped});
        play(true, 0, 500);
        expect("then the line of the pause menu", {L"! MOVE LIST, 1 of 2"});
        g.use(2, "ui_i_movelist"); g.text("QuickMoveListBaseLayer.Elements.QuickMovesRightLayer.Header", L"SPAWN"); g.label("QuickMoveListBaseLayer", "BuildOn");
        g.use(1, "ui_s_ListMenu"); g.label("screenFade", "Off");
        play(true, 0, 500); state("back in practice", true);
        expect("closing the pause menu stops the speech, and what was still due is dropped", {kStopped});
        g.label("screenFade", "Off");
        expect("only once", {});
        g.open(4, "ui_c_MsgBox"); g.text("msgBoxAnim.backing.buttons.navigationGroup.optionCenter", L"OK"); g.label("msgBoxAnim.backing.buttons.navigationGroup.optionCenter", "GainFocus");
        play(true, 0, 1500); state("a box over the fight", false); said.clear();
        play(true, 1, 100); state("the fighters move again", true);
    }
    {  // after a match: who won, what it paid, and then the line KONTINUE, which does not cut the rewards off (log of 2026-12-19)
        Game g;
        g.reader.set_sides(true, false);
        g.open(1, "ui_i_HUD_General");
        g.text("VictoryVis.endUI.wins.titleText.text", L"SPAWN"); g.label("VictoryVis.endUI.wins", "BuildOn"); g.wait(400);
        expect("the winner", {L"SPAWN WINS"});
        const std::string window = "ScreenVis.PlayersVis.Player_0.PlayerWindow.WalletVis", wallet = window + ".Wallet";
        g.open(2, "ui_i_EndOfMatch"); g.label("ScreenVis.PlayersVis.Player_0", "BuildOn"); g.label(window, "BuildOn");
        g.text(wallet + ".RewardTitle.Text", L"PERFORMANCE REWARDS"); g.label(wallet, "StartChoreo"); g.wait(250);
        for (const auto& [clip, amount] : {std::pair{".Koins", L"+1,229"}, std::pair{".Souls", L"+15"}, std::pair{".Chunks", L"+0"}}) { g.text(wallet + clip + ".Delta.plusText", amount); g.label(wallet + clip, "DeltaAppear"); }
        g.wait(400);
        expect("the rewards", {L"PERFORMANCE REWARDS: 1,229 Koins, 15 Soul Fragments"});
        g.open(3, "ui_s_ListMenu"); g.text(line + "0.menuItem.lockedState.centerJust.text", L"KONTINUE"); g.label(line + "0.menuItem", "GainFocus"); g.wait(400);
        expect("KONTINUE waits for them", {L"KONTINUE"});
    }
    {  // two copies of the chapter title say it once
        Game g;
        for (uintptr_t id : {1, 2}) { g.open(id, "ui_s_ChapterTitles"); g.label("", "BuildOn"); g.label("ChapterTitle", "BuildOn"); g.text("ChapterTitle.num.text", L"12. END OF AN ERA"); }
        g.wait(500);
        expect("a chapter title once", {L"12. END OF AN ERA"});
    }
    {  // a story chapter: "LOCKED" stands in every fight, also in the open ones
        Game g;
        g.open(1, "ui_s_StoryHUBDetails"); g.label("", "BuildOn");
        for (int i = 0; i < 2; ++i) {
            const std::string fight = "details.grid.item" + std::to_string(i);
            g.text(fight + ".FocusElement.locked.Text", L"LOCKED"); g.text(fight + ".FocusElement.focus.title.Text", i ? L"Hellfire" : L"Family Business");
            g.label(fight + ".FocusElement", i ? "Locked" : "Unlocked");
        }
        g.label("details.grid.item0", "GainFocus"); g.wait(400);
        expect("an open fight is not locked", {L"! Family Business, 1 of 2"});
    }
    {  // the pieces for one slot of gear: the first is chosen before the list opens, and locked ones tell where they are found
        Game g;
        g.open(1, "ui_s_GearTabs"); g.label("", "BuildOn"); g.label("Screen.TabsContainer.Tab_0", "BuildOn");
        const std::string parts = "Screen.PartsListVis.PartsList.Part_", slot = "Screen.TabsContainer.Tab_0.Tab.Slot_0.FocusElement.";
        const wchar_t* names[] = {L"Pythius", L"Xaphan"};
        for (int i = 0; i < 2; ++i) {
            g.text(parts + std::to_string(i) + ".FocusElement.LockState.GearIcon.PartName.text", names[i]);
            g.label(parts + std::to_string(i) + ".FocusElement.LockState.EquippedState", i ? "Locked" : "Equipped");
        }
        g.text(slot + "ItemText.text", L"Pythius"); g.text(slot + "RarityRibbon.RarityText.text", L"MORTAL");
        g.label(parts + "0", "GainFocus"); g.label("Screen.PartsListVis", "BuildOn_0"); g.wait(400);
        expect("the first piece is said when the list opens", {L"! Pythius, MORTAL, equipped, 1 of 2"});
        g.label(parts + "0", "LoseFocus"); g.label(parts + "1", "GainFocus");
        g.text(slot + "ItemText.text", L"Xaphan"); g.text(slot + "UnlockData.UnlockDescription.text", L"Found in The Towers of Time"); g.label(slot + "UnlockData", "On"); g.wait(400);
        expect("a locked piece says where it is found", {L"! Xaphan, MORTAL, Found in The Towers of Time, locked, 2 of 2"});
    }
    {  // kosmetics: skins are colored squares, cinematics have headings, and a closed list gives the cursor back to its slot (log of 2026-12-19)
        Game g;
        g.open(1, "ui_s_GearTabs"); g.label("", "BuildOn"); g.label("Screen.TabsContainer.Tab_1", "BuildOn");
        const std::string tab = "Screen.TabsContainer.Tab_1.Tab.", skins = tab + "Slot_0", cinematics = tab + "Slot_1", palette = "Screen.PaletteGridVis.PaletteGrid.Palette_", parts = "Screen.PartsListVis.PartsList.Part_";
        g.text(skins + ".FocusElement.SlotText.text", L"SKINS 2/40"); g.text(skins + ".FocusElement.ItemText.text", L"Hellspawn"); g.text(skins + ".FocusElement.RarityRibbon.RarityText.text", L"MORTAL");
        g.text(cinematics + ".SlotText.text", L"CINEMATICS 2/8");
        for (int i = 0; i < 2; ++i) { g.label(palette + std::to_string(i) + ".FocusElement", "Unlocked"); g.label(palette + std::to_string(i) + ".EquippedVis", i ? "Unequipped" : "Equipped"); }
        g.label(palette + "0", "GainFocus"); g.label(skins, "Selected"); g.label("Screen.PaletteGridVis", "BuildOn"); g.wait(400);
        expect("the chosen skin", {L"! Hellspawn, MORTAL, equipped, 1 of 2"});
        g.label(palette + "0", "LoseFocus"); g.label(palette + "1", "GainFocus");
        g.text(skins + ".FocusElement.ItemText.text", L"Angel of Mercy"); g.text(skins + ".FocusElement.RarityRibbon.RarityText.text", L"ELDER"); g.wait(400);
        expect("another skin", {L"! Angel of Mercy, ELDER, 2 of 2"});
        g.label(palette + "1", "LoseFocus"); g.label(skins, "UnSelected"); g.label("Screen.PaletteGridVis", "BuildOff"); g.wait(400);
        expect("back on the slot", {L"! SKINS 2/40, Angel of Mercy, ELDER, 1 of 2"});
        g.label(parts + "0.FocusElement", "Header"); g.label(parts + "0", "Locked"); g.text(parts + "0.FocusElement.headerName.headerText.text", L"VICTORIES");
        g.label(parts + "1", "Base"); g.text(parts + "1.FocusElement.LockState.GearIcon.PartName.text", L"Malebolgia"); g.label(parts + "1.FocusElement.LockState.EquippedState", "Checked");
        g.label(skins, "LoseFocus"); g.label(parts + "0", "GainFocus"); g.label(cinematics, "Selected"); g.label("Screen.PartsListVis", "BuildOn_1");
        g.text(cinematics + ".IconPreview.ItemText.text", L"VICTORIES"); g.wait(400);
        expect("a heading is not locked", {L"! VICTORIES, 1 of 2"});
        g.label(parts + "0", "LoseFocus"); g.label(parts + "1", "GainFocus"); g.text(cinematics + ".IconPreview.ItemText.text", L"Malebolgia"); g.wait(400);
        expect("a chosen victory", {L"! Malebolgia, equipped, 2 of 2"});
        g.label(parts + "1", "LoseFocus"); g.label("Screen.PartsListVis", "BuildOff_1"); g.label(cinematics, "UnSelected"); g.wait(400);
        expect("the slot without the last piece", {L"! CINEMATICS 2/8, 2 of 2"});
    }
    {  // pause menu, VARIATIONS: filled when the menu opens, shown later by a label of the whole movie (log of 2026-12-19)
        Game g;
        g.open(1, "ui_i_PauseLoadout");
        g.reader.token_learned(L"$1FK", L"FK");
        for (const char* side : {"P1", "P2"}) {
            const std::string panel = std::string("base.") + side + "_Panel.";
            const bool own = side[1] == '1';
            for (int i = 0; i < 3; ++i) g.text(panel + "ability" + std::to_string(i) + ".emptySlotDesc.Text", L"NO ABILITY EQUIPPED");
            g.text(std::string("base.") + side + "_Name.Text", own ? L"SPAWN" : L"SUB-ZERO");
            const std::vector<std::pair<const wchar_t*, const wchar_t*>> abilities = own ? std::vector<std::pair<const wchar_t*, const wchar_t*>>{{L"Charging Hellspawn", L"Charges."}, {L"Charging Hellspawn", L"Charges."}, {L"Soul Forfeit", L"A buff."}}
                                                                                          : std::vector<std::pair<const wchar_t*, const wchar_t*>>{{L"Rising Ice", L"Leap upward."}, {L"Cold Shoulder", L"Shoulder charge."}, {L"None", L""}};
            for (int i = 0; i < 3; ++i) {
                const std::string ability = panel + "ability" + std::to_string(i);
                g.text(ability + ".abilityName.Text", abilities[i].first); g.text(ability + ".abilityInputs.Text", *abilities[i].second ? L"[$1FK]" : L""); g.text(ability + ".abilityDesc.Text", abilities[i].second);
                g.label(ability, *abilities[i].second ? "normal" : "empty");
            }
        }
        g.wait(2000);
        expect("variations not open yet", {});
        for (int visit = 0; visit < 2; ++visit) {
            g.label("", "BuildOn"); g.wait(600);
            expect("variations in the pause menu", {L"You: SPAWN, Charging Hellspawn: Cross, Charges. Soul Forfeit: Cross, A buff.", L"Opponent: SUB-ZERO, Rising Ice: Cross, Leap upward. Cold Shoulder: Cross, Shoulder charge. NO ABILITY EQUIPPED"});
            g.label("", "BuildOff"); g.wait(600);
        }
    }
    {  // the fights behind the title screen: the logo comes after "Fight"
        Game g;
        const auto fight = [&] { g.open(2, "ui_i_HUD_General"); g.text("matchStartMsg.fightText.Text", L"FIGHT"); g.label("matchStartMsg", "BuildOn"); g.wait(600); };
        g.open(1, "ui_s_ListMenu"); g.text("pressStart.message.text", L"PRESS ANY BUTTON"); fight();
        expect("title screen fights are silent", {});
        g.reader.movie_closed(2); g.use(1, "ui_s_ListMenu"); g.text("pressStart.message.text", L"PRESS ANY BUTTON");
        g.text(line + "0.menuItem.lockedState.centerJust.text", L"VERSUS"); g.label(menu + "menuLines", "Lines1"); g.label(line + "0.menuItem", "GainFocus"); g.wait(400); said.clear();
        fight();
        expect("a fight from the menu is not", {L"FIGHT"});
    }
    {  // the health bars of the Kombat Kard are no fight
        Game g;
        g.open(1, "ui_s_KombatKardModule");
        g.call("module.HealthBar.SetHealthBarAmounts", "1 , 0.5"); g.call("module.HealthBar.SetHealthBarAmounts", "1 , 0.7");
        if (g.reader.is_fighting()) { ++failed; std::printf("FAIL the Kombat Kard taken for a fight\n"); }
    }
    {  // currencies: the menus fill a closed wallet, the shop shows its own, and the Kard has tokens
        Game g;
        const auto check = [&](const char* test, const wchar_t* wanted) { said = {g.reader.currency()}; expect(test, {wanted}); };
        check("nothing known", L"");
        const auto fill = [&](const std::string& wallet, std::vector<std::pair<const char*, const wchar_t*>> slots) {
            int i = 0;
            for (const auto& [icon, amount] : slots) { const std::string slot = wallet + ".Currency" + std::to_string(i++); g.label(slot + ".icon", icon); g.text(slot + ".text.text", amount); }
        };
        g.open(1, "ui_s_KombatKardModule"); fill("previewVis.preview.walletVis.wallet", {{"Koin", L"0"}, {"Premium", L"0"}}); fill("previewVis.preview.walletVis.wallet", {{"Koin", L"123,400"}, {"Premium", L"510"}});
        check("wallet of the closed Kard", L"Last seen: 123,400 Koins, 510 Time Krystals");
        fill("previewVis.preview.walletVis.wallet", {{"Koin", L"123,400"}, {"Soul", L"2,100"}, {"Heart", L"350"}});
        check("its pictures change", L"Last seen: 123,400 Koins, 510 Time Krystals, 2,100 Soul Fragments, 350 Hearts");
        g.open(2, "ui_s_KombatFeedModal"); g.label("", "BuildOn"); g.label("modal.extrasVis", "BuildOn"); g.label("modal.extrasVis.extras.walletVis", "On");
        fill("modal.extrasVis.extras.walletVis.wallet", {{"Premium", L"560"}, {"EasyFatality", L"0"}, {"SkipFight", L"2"}, {"XPBoost", L"1"}});
        check("wallet of the shop", L"560 Time Krystals, 2 Skip Fight Tokens, 0 Easy Fatality Tokens, 1 Gear Level Up Tokens. Last seen: 123,400 Koins, 2,100 Soul Fragments, 350 Hearts");
        g.reader.movie_closed(2); g.reader.movie_closed(1);
        g.open(3, "ui_i_EndOfMatch"); g.text("ScreenVis.PlayersVis.Player_0.PlayerWindow.WalletVis.Wallet.Koins.text", L"127,200"); g.text("ScreenVis.PlayersVis.Player_1.PlayerWindow.WalletVis.Wallet.Koins.text", L"7");
        g.reader.movie_closed(3);
        check("after a fight, only the own one", L"Last seen: 127,200 Koins, 560 Time Krystals, 2,100 Soul Fragments, 350 Hearts, 2 Skip Fight Tokens, 0 Easy Fatality Tokens, 1 Gear Level Up Tokens");
        g.open(4, "ui_i_movelist"); g.text("MoveListBaseLayer.Elements.FrameDataLayer.MoveListWalletMain.MoveListWalletText.text", L" [skipFight] 3  [easyFat] 4 "); g.reader.movie_closed(4);
        check("tokens in the move list", L"Last seen: 127,200 Koins, 560 Time Krystals, 2,100 Soul Fragments, 350 Hearts, 3 Skip Fight Tokens, 4 Easy Fatality Tokens, 1 Gear Level Up Tokens");
        said.clear();
    }
    {  // the fighter under the cursor in Kustomize, and what the player has for that one (log of 2026-12-19)
        Game g;
        g.open(2, "ui_s_GearCharacterSummary"); g.open(1, "ui_ps_CharSelectGrid"); g.label("playerInfo", "BuildOn"); g.label("playerInfo.p1Info", "BuildOn");
        const auto choose = [&](const wchar_t* name, const wchar_t* masks) {
            g.use(1, "ui_ps_CharSelectGrid"); g.text("playerInfo.p1Info.info.nameText", name);
            g.use(2, "ui_s_GearCharacterSummary"); g.text("ScreenVis.TitleMain.text", name); g.text("ScreenVis.TitleRow_2.text", L"AUGMENTS");
            g.text("ScreenVis.ItemRow_0.ItemNameText.text", L"MASKS"); g.text("ScreenVis.ItemRow_0.ItemNumText.text", masks); g.label("ScreenVis.ItemRow_0.newNotification", "On");
            g.text("ScreenVis.ItemRow_7.ItemNameText.text", L"BRUTALITIES"); g.text("ScreenVis.ItemRow_7.ItemNumText.text", L"2/???"); g.label("ScreenVis.ItemRow_7.newNotification", "Off");
            g.text("ScreenVis.Augment_0.ItemNameText.text", L"SOUL"); g.text("ScreenVis.Augment_0.ItemNumText.text", L"5"); g.label("ScreenVis.Augment_0", "On");
            g.label("", "BuildOn"); g.wait(600);
        };
        choose(L"SCORPION", L"4/33");
        expect("fighter and collection", {L"! SCORPION, MASKS 4/33 new, BRUTALITIES 2, AUGMENTS: SOUL 5"});
        choose(L"RAIDEN", L"4/34");
        expect("the augments are the same for all", {L"! RAIDEN, MASKS 4/34 new, BRUTALITIES 2"});
    }
    {  // the AI page of a fighter: its heading is in another movie
        Game g;
        g.open(1, "ui_s_GearTabs");
        const std::string title = "Screen.HeaderVisParent.HeaderVis.Title_", ai = "ScreenVis.AIFighter.";
        const wchar_t* titles[] = {L"GEAR", L"KOSMETICS", L"ABILITIES", L"AI BEHAVIOR"};
        for (int i = 0; i < 4; ++i) g.text(title + std::to_string(i) + ".FocusElement.text", titles[i]);
        g.label("Screen", "BuildOn"); g.label(title + "3", "GainFocus");
        g.open(2, "ui_s_GearAIFighter");
        g.text(ai + "AIFighterGrid.Attribute_0.AttributeName.text", L"GRAPPLING"); g.text(ai + "AIFighterGrid.Attribute_1.AttributeName.text", L"ZONING");
        g.text(ai + "AIFighterGrid.Attribute_0.BarNumber.text", L"15"); g.text(ai + "AIFighterGrid.Attribute_1.BarNumber.text", L"45");
        g.text(ai + "AIFighterManagement.ManagementUsedText.text", L"60"); g.text(ai + "AIFighterManagement.ManagementUsedText.text2", L"/60");
        g.label("ScreenVis", "BuildOn"); g.label(ai + "AIFighterGrid.Attribute_0", "GainFocus"); g.wait(600);
        expect("AI page", {L"! AI BEHAVIOR, 4 of 4, GRAPPLING, 15, 60/60 points used, 1 of 2"});
        g.text(ai + "AIFighterGrid.Attribute_0.BarNumber.text", L"14"); g.text(ai + "AIFighterManagement.ManagementUsedText.text", L"59"); g.wait(600);
        expect("a point less", {L"! 14", L"59/60 points used"});
        g.label(ai + "AIFighterGrid.Attribute_0", "LoseFocus"); g.label(ai + "AIFighterGrid.Attribute_1", "GainFocus"); g.wait(600);
        expect("the next attribute without the heading", {L"! ZONING, 45, 2 of 2"});
    }
    {  // prices of the premium shop are in Time Krystals
        Game g;
        const std::string shop = "modal.navElements.pages.FocusElement.premiumShop", price = shop + ".page.PurchaseRow0.row.Price";
        g.open(1, "ui_s_KombatFeedModal"); g.label("", "BuildOn"); g.label(shop, "BuildOn"); g.label(shop + ".page.PurchaseRow0", "On"); g.label(price, "Discount");
        g.text(price + ".CurrencyText.text", L"400"); g.text(price + ".DiscountText.text", L"500"); g.wait(600);
        expect("price", {L"400 Time Krystals, before: 500 Time Krystals"});
    }
    {  // leaderboards: the player's own line has no cursor
        Game g;
        const std::string board = "Leaderboard.", own = board + "RowGridNav.RowSelf.RowType.";
        g.open(1, "ui_o_Leaderboards"); g.label("", "BuildOn"); g.text(board + "ColumnGridNav.Column_1.Title.Text", L"SCORE");
        g.text(own + "PlayerModule.gamertag.gamertagText.text", L"someone"); g.text(own + "RankText.Text", L"120500"); g.text(own + "RowText_0.Text", L"900100"); g.wait(600);
        expect("own rank", {L"You: rank 120500, SCORE 900100"});
        g.open(2, "ui_s_TowersMain");
        const std::string dash = "ScreenVis.Screen.RaceAgainstTimeDashboardVis", race = dash + ".RaceAgainstTimeDashboardMain.RaceAgainstTimeMain";
        g.text(race + ".RaceAgainstTime.RATLeaderboard.RankHeaderText", L"RANK"); g.text(race + ".RaceAgainstTime.RATLeaderboard.ScoreHeaderText", L"SCORE");
        g.text(race + ".RaceAgainstTime.RATLeaderboard.RowSelf.RankText.Text", L"12"); g.text(race + ".RaceAgainstTime.RATLeaderboard.RowSelf.ScoreText.Text", L"3400"); g.wait(600);
        expect("race against time still closed", {});
        for (const std::string& clip : {std::string("ScreenVis"), dash, dash + ".RaceAgainstTimeDashboardMain", race}) g.label(clip, "BuildOn");
        g.label(race + ".RaceAgainstTime", "RATLeaderboard"); g.wait(600);
        expect("own place in race against time", {L"You: RANK 12, SCORE 3400"});
    }
    {  // AI battles
        Game g;
        g.open(1, "ui_s_AIF_SelectOpponent");
        const std::string list = "BaseGridSelect.Elements.GridSelectInterface.";
        g.text(list + "Header.RankText", L"RANK"); g.text(list + "Header.WinLossText", L"WINS/LOSSES"); g.text(list + "Cell_0.FocusElement.Stats.Rank", L"7"); g.text(list + "Cell_0.FocusElement.Stats.WinLoss", L"30/4");
        g.label("BaseGridSelect", "BuildOn"); g.label(list + "Cell_0", "GainFocus"); g.wait(600);
        expect("an opponent's figures", {L"! RANK 7, WINS/LOSSES 30/4"});
        g.open(2, "ui_s_AIF_EndMatch");
        g.text("EndScreenVis.playerTeam.WinnerTextVis.WinnerText.Text", L"WINNER");
        int i = 0;
        for (const char* result : {"Winner", "Loser", "NoFight"}) g.label("EndScreenVis.playerTeam.teamDetails.results" + std::to_string(i++), result);
        g.label("", "BuildOn"); g.label("EndScreenVis", "BuildOn"); g.label("EndScreenVis.playerTeam", "BuildOn"); g.label("EndScreenVis.playerTeam.WinnerTextVis", "BuildOn"); g.wait(600);
        expect("results of a team", {L"You: WINNER, fighter 1 won, fighter 2 lost, fighter 3 did not fight"});
        g.open(3, "ui_s_AIF_BattleLog");
        const std::string tabs = "BaseGridSelect.TextVis.ScreenTextVis";
        g.label("BaseGridSelect", "BuildOn"); g.text(tabs + ".AttackingTextVis.Header.Text", L"ATTACKING"); g.text(tabs + ".DefendingTextVis.Header.Text", L"DEFENDING"); g.wait(600); said.clear();
        g.label(tabs, "DefendingScreen"); g.wait(600);
        expect("the other page of the battle log", {L"! DEFENDING"});
    }
    {  // speech button in a fight: lives of a team, Erron Black's bullets
        Game g;
        g.open(1, "ui_i_HUD_Health");
        g.text("HUDBase.timerVis.timer.text", L"90"); g.wait(50); g.text("HUDBase.timerVis.timer.text", L"89");
        g.label("HUDBase.top.leftPlayer.stockBar", "Stock3"); g.label("HUDBase.top.leftPlayer.stockBar.marker0", "BuildOn"); g.label("HUDBase.top.leftPlayer.stockBar.marker1", "On"); g.label("HUDBase.top.leftPlayer.stockBar.marker2", "BuildOff");
        g.open(2, "ui_i_HUD_SuperMeter"); g.label("vis", "BuildOn"); g.label("vis.gauge.ERR_Bullet", "BuildOn"); g.text("vis.gauge.ERR_Bullet.Err_BulletCounterVis.bCountTextFlip.bCountLeft.text", L"x 8");
        g.wait(50); said.clear(); g.reader.speech_button(true, g.now); g.wait(60); g.reader.speech_button(false, g.now);
        expect("status with lives and bullets", {L"! Your team lives 2, Bullets x 8, Time 89"});
    }
    {  // options: the tab stands in another movie, and "OFF" is no part of "OFFLINE" (log of 2026-12-19)
        Game g;
        const std::string tabs = "optionsVis.options.tabs.Title_", cell = "BaseOptionsScreen.Elements.GridSelectInterface.Cell_";
        g.open(1, "ui_s_OptionsModule");
        g.text(tabs + "0.FocusElement.text", L"GAMEPLAY"); g.text(tabs + "1.FocusElement.text", L"ONLINE"); g.label("optionsVis", "BuildOn"); g.label("optionsVis.options", "BuildOn"); g.label(tabs + "1", "GainFocus");
        g.open(2, "ui_s_Options"); g.label("BaseOptionsScreen", "BuildOn");
        for (const char* i : {"0", "1"}) {
            g.label(cell + i + ".FocusElement.ToggleInterface", "On"); g.label(cell + i, "Show");
            g.text(cell + i + ".FocusElement.ToggleInterface.option.MeterLabel.Text", *i == '0' ? L"OFFLINE INPUT DELAY" : L"SHOW PING");
            g.text(cell + i + ".FocusElement.ToggleInterface.option.ToggleElement.ValueText", L"OFF");
        }
        g.label(cell + "0", "GainFocus"); g.wait(600);
        expect("page and value", {L"! ONLINE, 2 of 2, OFFLINE INPUT DELAY, OFF, 1 of 2"});
        g.label(cell + "0", "LoseFocus"); g.label(cell + "1", "GainFocus"); g.wait(600);
        expect("the page once", {L"! SHOW PING, OFF, 2 of 2"});
    }
    {  // the store: what a bundle has, and the button of things sold by number in the same line
        Game g;
        const std::string shop = "modal.navElements.pages.FocusElement.premiumShop", item = shop + ".page.grid.item0.item";
        g.open(1, "ui_s_KombatFeedModal"); g.label("", "BuildOn"); g.label(shop, "BuildOn"); g.text(item + ".FocusElement.nameText.Text", L"KONSUMABLE"); g.label(item, "GainFocus");
        g.text(shop + ".page.title.Text", L"TOKENS"); g.text(shop + ".page.PurchaseQuantityPrompt.row.ButtonPrompt.buttonText", L"[A] SELECT QUANTITY"); g.label(shop + ".page.PurchaseQuantityPrompt", "On");
        g.reader.function_called(1, "ui_s_KombatFeedModal", "_root." + shop + ".page.body.setText", "Cheaper.\nItems:\nSKIN One\nGEAR Two\n ,Cheaper.\nItems:\nSKIN One\nGEAR Two\n ", g.now); g.wait(600);
        expect("bundle", {L"! KONSUMABLE, TOKENS, Cheaper. Items: SKIN One, GEAR Two, A SELECT QUANTITY"});
    }
    {  // names and typed text
        const std::pair<const char*, const char*> typed[] = {{"ui_o_ChatLobby", "a.ChatInterfaceElement.Text"}, {"ui_s_ReportPlayer", "ScreenVis.ScreenMain.CommentText.text"}, {"ui_i_HUD_SpeechToText", "speechToTextVis.msgBox.Text"}};
        for (const auto& [movie, path] : typed) if (!is_typed(movie, path)) { ++failed; std::printf("FAIL typed %s\n", path); }
        const std::pair<const char*, const char*> names[] = {{"ui_ps_CharGrid", "playerSelectPos.playerSelectGrid.P1OnlineInfo.userVis.onlineID.onlineName.Text"}, {"ui_s_Options", "BaseOptionsScreen.Elements.GridSelectInterface.Profile.Name.Text"},
            {"ui_s_ReportPlayer", "ScreenVis.ScreenMain.PlayerName.playerName.text"}, {"ui_o_ConnectingOverlay", "match1.whoCallOutText1.text"}, {"ui_s_ListMenu", "bottomLeftMsg.gamertagText.text"}};
        for (const auto& [movie, path] : names) if (!is_account_name(movie, path)) { ++failed; std::printf("FAIL account name %s\n", path); }
        if (is_account_name("ui_s_StoryQTE", "baseScreen.leftPlayerNameTransitions.leftPlayerName.Text")) { ++failed; std::printf("FAIL fighter taken for an account\n"); }
    }
    std::printf(failed ? "%d FAILED\n" : "all passed\n", failed);
    return failed != 0;
}
