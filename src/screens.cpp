// SPDX-License-Identifier: GPL-3.0-only
#include "screens.h"

#include <cwctype>
#include <map>
#include <set>

namespace mka {
namespace {

bool contains(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

}  // namespace

bool has_fragment(const std::string& path, const char* fragment) {
    const size_t end = find_fragment(path, fragment);
    return end == path.size() || (end != std::string::npos && path[end] == '.');
}

const std::vector<TextGroup>& text_groups() {
    using G = TextGroup;
    static const std::vector<TextGroup> kGroups = {
        // Message boxes. The buttons come last because they say how to answer.
        {G::Alert, "ui_c_MsgBox", {"backing.titleTextVis.textVis.title.text", "msgBoxAnim.mainText.messaging", "navigationGroup.optionLeft", "navigationGroup.optionLeftButton",
            "navigationGroup.optionCenter", "navigationGroup.optionCenterButton", "navigationGroup.optionRight", "navigationGroup.optionRightButton"}, 0, true},
        {G::Alert, "ui_s_BetaMsgBox", {"backing.titleTextVis.textVis.title.text", "msgBoxAnim.mainText.messaging", "navigationGroup.optionLeft", "navigationGroup.optionLeftButton",
            "navigationGroup.optionCenter", "navigationGroup.optionCenterButton", "navigationGroup.optionRight", "navigationGroup.optionRightButton"}, 0, true},
        {G::Alert, "ui_s_BigPopUp", {"defaultInfoVis.TitleText", "defaultInfoVis.DescriptionText", "defaultInfoVis.PageText", "defaultInfoVis.navText.text",
            "fullscreenInfoVis.TitleText", "fullscreenInfoVis.DescriptionText", "fullscreenInfoVis.navText.text"}, 0, true},

        // Main and pause menu.
        {G::Screen, "ui_s_ListMenu", {"pressStart.message.text"}},
        {G::Detail, "ui_s_ListMenu", {"bottomLeftMsg.message.text"}},
        {G::Detail, "ui_s_MainMenuModules", {"DescTextVis.text.Text"}},
        {G::Screen, "ui_s_BetaBoot", {"betaMsg.Text"}},
        {G::Screen, "ui_s_legal", {"SeizureVis.Warning.Text", "legal.line#"}},
        {G::Screen, "ui_s_ThankYou", {"textVis.text", "animBase.intro.msgText", "animBase.details.featureText", "animBase.details.dateText"}},
        {G::Screen, "ui_s_Upsell", {"messageScreen.header", "messageScreen.message", "messageScreen.callToAction.text", "promptSingular.text", "promptDouble.textFirst", "promptDouble.textSecond",
            "promptTriple.textFirst", "promptTriple.textSecond", "promptTriple.textThird", "doubleImageScreen.header", "productLeft.header", "productLeft.message", "productLeft.callToAction.text",
            "productLeft.prompt.text", "productRight.header", "productRight.message", "productRight.callToAction.text", "productRight.prompt.text", "doubleImageScreen.prompt.text", "banner.prompt.text"}},

        // Fighter select: the cursor has no text of its own; the name stands beside the picture.
        {G::Cursor, "ui_ps_CharGrid", {"P1module.charNameState.nameText.textSize.Text", "P1module.charNameLeftGrid.textSize.Text"}, 1},
        {G::Cursor, "ui_ps_CharGrid", {"P2module.charNameState.nameText.textSize.Text", "P2module.charNameLeftGrid.textSize.Text"}, 2},
        {G::Detail, "ui_ps_CharGrid", {"P1module.comingSoonText.Text", "P1module.comingSoonTextCentered.Text", "P1module.InstallStatus.Text"}, 1},
        {G::Detail, "ui_ps_CharGrid", {"P2module.comingSoonText.Text", "P2module.comingSoonTextCentered.Text", "P2module.InstallStatus.Text"}, 2},
        {G::Detail, "ui_ps_CharGrid", {"P1module.loadouts.loadoutFrame.frameVis.ExpandVariationPos.ExpandVariationCallout.buttonText", "P1module.settingsIcon.callout.Text"}, 1},
        {G::Detail, "ui_ps_CharGrid", {"P2module.loadouts.loadoutFrame.frameVis.ExpandVariationPos.ExpandVariationCallout.buttonText", "P2module.settingsIcon.callout.Text"}, 2},
        {G::Detail, "ui_ps_CharGrid", {"playerSelectGrid.lockInfo.lockMsg.Text"}},
        {G::Screen, "ui_ps_CharGrid", {"P1module.loadouts.loadoutFrame.frameVis.titleText"}, 1},
        {G::Screen, "ui_ps_CharGrid", {"P2module.loadouts.loadoutFrame.frameVis.titleText"}, 2},
        {G::Screen, "ui_ps_CharGrid", {"P1module.optionBox.panelHeader.headerText.Text"}, 1},
        {G::Screen, "ui_ps_CharGrid", {"P2module.optionBox.panelHeader.headerText.Text"}, 2},
        // The variation under the cursor, "II. Inner Demon"; the one beside the fighter's name is not on the screen yet. Then what is in it.
        {G::Cursor, "ui_ps_CharGrid", {"P1module.loadouts.loadoutFrame.frameVis.LoadoutSelectButton.LoadoutNameText.text"}, 1},
        {G::Cursor, "ui_ps_CharGrid", {"P2module.loadouts.loadoutFrame.frameVis.LoadoutSelectButton.LoadoutNameText.text"}, 2},
        {G::Detail, "ui_ps_CharGrid", {"P1module.loadouts.loadoutFrame.frameVis.warningBanner.warningText.Text",
            "P1module.VariationSummaryPopup.VariationSummaryMain.AbilityItem_#.AbilityNameText.text", "P1module.VariationSummaryPopup.VariationSummaryMain.AbilityItem_#.AbilityButtonsText.text",
            "P1module.VariationSummaryPopup.VariationSummaryMain.noAbilitiesMsg.msgText.Text",
            "P1module.VariationSummaryPopup.VariationSummaryMain.AugmentItem_#.AugmentNameText.text", "P1module.VariationSummaryPopup.VariationSummaryMain.noAugmentsMsg.msgText.Text",
            "P1module.VariationSummaryPopup.VariationSummaryMain.AttributeItem_#.AttributeName.text", "P1module.VariationSummaryPopup.VariationSummaryMain.AttributeItem_#.BarNumber.text"}, 1},
        {G::Detail, "ui_ps_CharGrid", {"P2module.loadouts.loadoutFrame.frameVis.warningBanner.warningText.Text",
            "P2module.VariationSummaryPopup.VariationSummaryMain.AbilityItem_#.AbilityNameText.text", "P2module.VariationSummaryPopup.VariationSummaryMain.AbilityItem_#.AbilityButtonsText.text",
            "P2module.VariationSummaryPopup.VariationSummaryMain.noAbilitiesMsg.msgText.Text",
            "P2module.VariationSummaryPopup.VariationSummaryMain.AugmentItem_#.AugmentNameText.text", "P2module.VariationSummaryPopup.VariationSummaryMain.noAugmentsMsg.msgText.Text",
            "P2module.VariationSummaryPopup.VariationSummaryMain.AttributeItem_#.AttributeName.text", "P2module.VariationSummaryPopup.VariationSummaryMain.AttributeItem_#.BarNumber.text"}, 2},
        {G::Cursor, "ui_ps_CharGrid", {"difficultySelect.titleBox.titleText", "difficultySelect.optionBox.optionText"}},
        {G::Detail, "ui_ps_CharGrid", {"AIFighterVis.leftTeam.fighterTeam.SelectTeamTitle", "AIFighterVis.leftTeam.fighterTeam.statBox.helpTextVis.text",
            "AIFighterVis.rightTeam.fighterTeam.SelectTeamTitle", "AIFighterVis.rightTeam.fighterTeam.statBox.helpTextVis.text"}},
        {G::Detail, "ui_ps_CharGrid", {"playerSelectGrid.OpponentModeSwitch.ButtonPrompt.Text"}},
        {G::Cursor, "ui_ps_CharSelectGrid", {"playerInfo.p1Info.info.nameText"}, 1},
        {G::Cursor, "ui_ps_CharSelectGrid", {"playerInfo.p2Info.info.nameText"}, 2},
        {G::Detail, "ui_ps_CharSelectGrid", {"purchaseMsgVis.purchaseMsg.purchaseMsg.Text", "purchaseMsgVis.purchaseMsg.comingSoonMsg.Text", "InstallVis.InstallStatus.Text"}},
        {G::Cursor, "ui_ps_ArenaSelect", {"p1ArenaName.arenaName.Text"}, 1},
        {G::Cursor, "ui_ps_ArenaSelect", {"p2ArenaName.arenaName.Text"}, 2},
        {G::Cursor, "ui_ps_ArenaSelect", {"centerArenaName.arenaName.Text"}},
        {G::Screen, "ui_ps_ArenaSelect", {"InfoTextVis.InfoText.text", "grid.contestedMessage.message.Text"}},
        {G::Screen, "ui_s_ArenaFilter", {"arenaFilter.headerText.Text", "arenaFilter.instructionalText.Text"}},
        {G::Detail, "ui_s_ArenaFilter", {"arenaFilter.arenaName.Text"}},

        // Abilities of a variation, and augments.
        {G::Screen, "ui_s_AugmentSelect", {"socketSelect.currentAugment"}},
        {G::Screen, "ui_s_Abilities", {"SideMain.AbilitiesList.headerText", "AbilityPresets.AbilityPresetsHeader.text"}},
        {G::Detail, "ui_s_Abilities", {"SideMain.ActiveAbility.AbilityDescription.text", "SideMain.ActiveAbility.ReqDescription.text"}},
        {G::Alert, "ui_s_Abilities", {"SideMain.ActiveAbility.Warning.msg.text", "AbilityPresets.Warning.msg.text"}},
        {G::Alert, "ui_s_Abilities", {"popUpWindowVis.popUpWindow.popUpText.Text", "popUpWindowVis.popUpWindow.buttonText.Text"}, 0, true},

        // Fight display. Health, meters, Fatal Blow, Finish Him and combos are handled in the reader.
        {G::Fight, "ui_i_HUD_General", {"centerMessage.msg.text"}},
        {G::Fight, "ui_i_HUD_General", {"roundMessages.roundCountMessageVis.roundCountMessage.Text", "matchStartMsg.fightText.Text"}},
        {G::Fight, "ui_i_HUD_General", {"roundWinner.messageVis.winnerText.Text"}},
        {G::Fight, "ui_i_HUD_General", {"VictoryVis.endUI.wins.titleText.text", "VictoryVis.endUI.flawlessText.centerTitleText.text", "winGraphic.quitality.textLayer.text"}},
        {G::Fight, "ui_i_HUD_General", {"leftNotification.notificationStyle.notification.leftTitleText.text", "leftNotification.notificationStyle.notification.rightTitleText.text",
            "leftNotification.notificationStyle.notification.leftDescText.text", "leftNotification.notificationStyle.notification.rightDescText.text"}, 1},
        {G::Fight, "ui_i_HUD_General", {"rightNotification.notificationStyle.notification.leftTitleText.text", "rightNotification.notificationStyle.notification.rightTitleText.text",
            "rightNotification.notificationStyle.notification.leftDescText.text", "rightNotification.notificationStyle.notification.rightDescText.text"}, 2},
        {G::Fight, "ui_i_HUD_General", {"leftSmallNote.msg.leftNote.text", "leftSmallNote.msg.rightNote.text"}, 1},
        {G::Fight, "ui_i_HUD_General", {"rightSmallNote.msg.leftNote.text", "rightSmallNote.msg.rightNote.text"}, 2},
        {G::Fight, "ui_i_HUD_General", {"challengeBox.box.title.Text", "challengeBox.box.desc.desc.Text", "challengeBox.box.desc.descCenter.Text", "challengeBox.box.message.Text"}},
        {G::Fight, "ui_i_HUD_General", {"challengeBox.box.progress.completed.Text", "challengeBox.box.progress.total.Text"}, 0, true},
        {G::Fight, "ui_i_HUD_General", {"groupMessageVis.groupMessageText.Text", "groupMessageVis.banner.modifierVis.desc.descCenter.Text"}},
        {G::Fight, "ui_i_HUD_Friendship", {"winsTextAnim.winsText.message.Text", "flawlessTextAnim.flawlessText.message.Text"}},
        {G::Fight, "ui_i_HUD_Health", {"brutality.winsTextAnim.winsText.winsCenterText.Text", "brutality.flawlessTextAnim.flawlessText.flawlessCenterText.Text",
            "quitality.winsTextAnim.winsText.winsCenterText.Text", "quitality.flawlessTextAnim.flawlessText.flawlessCenterText.Text"}},
        {G::Fight, "ui_i_HUD_Health", {"leftPlayer.lastHit.critAnim.critText.critLeft.text", "leftPlayer.lastHit.critAnim.critText.critRight.text"}},
        {G::Fight, "ui_i_HUD_Health", {"rightPlayer.lastHit.critAnim.critText.critLeft.text", "rightPlayer.lastHit.critAnim.critText.critRight.text"}},
        {G::Fight, "ui_i_HUD_AllForOne", {"winPopUp.winText.Text"}},
        {G::Fight, "ui_s_ChallengesHUD", {"box.title.Text", "box.desc.Text", "box.message.Text"}},
        {G::Fight, "ui_s_ChallengesHUD", {"box.progress.completed.Text", "box.progress.total.Text"}, 0, true},

        // Tutorials. A new instruction comes before what is still being said about the fight. Combo lessons: lessons.cpp.
        {G::Alert, "ui_i_Tutorial", {"PromptVis.title.text", "PromptVis.descriptionVis.description.descriptionText"}, 0, true},
        {G::Screen, "ui_i_Tutorial", {"NumTimesVis.NumTimes.TextVis.Text"}},
        {G::Screen, "ui_i_Tutorial", {"TipVis.Tip.tipText"}},
        {G::Screen, "ui_i_Tutorial", {"QuestTracker.QuestTitle.QuestVis.Text", "QuestTracker.quest#.summary.color.Text"}},
        {G::Screen, "ui_s_TutorialHUBDetails", {"PanelType.CategoryHeaderText"}},
        {G::Detail, "ui_s_TutorialHUBDetails", {"CategoryRewardVis.CategoryReward.RewardText.text"}},
        {G::Detail, "ui_s_TutorialHUBDetails", {"ActiveLessonVis.Box.LessonDescriptionText", "ActiveLessonVis.Box.LessonRewardVis.Reward.LessonRewardText.text"}},

        // Rewards and results.
        {G::Alert, "ui_i_UniversalUnlock", {"unlockBacking.smallHeader.Text", "unlockBacking.largeHeader.Text", "RewardCards.Reward#.Card.RewardTitle", "RewardCards.Reward#.Card.RewardName", "RewardCards.Reward#.Card.RewardAsset.rarity.rarityText",
            "RewardCards.Reward#.Card.RewardAsset.bodyText.Text", "RewardCards.Reward#.Card.RewardAsset.augmentText.Text", "CardArrayVis.rewardCard#.RewardTitle", "CardArrayVis.rewardCard#.RewardName", "CardArrayVis.rewardCard#.RewardAsset.rarity.rarityText",
            "CardArrayVis.rewardCard#.RewardAsset.bodyText.Text", "CardArrayVis.rewardCard#.RewardAsset.augmentText.Text"}},
        {G::Screen, "ui_i_UniversalUnlock", {"buttonPromptVis.prompt.Text"}},
        {G::Screen, "ui_i_EndOfMatch", {"PerformancePanel.Grid.Header_#.text", "PerformancePanel.Grid.RowTitle_#.text", "PerformancePanel.Grid.Grid_#_#.text", "PerformancePanel.Grid.Footer_#.text", "PerformancePanel.Grid.FooterTitle.text"}},  // result_table in the reader makes rows of it
        {G::Screen, "ui_i_EndOfMatch", {"Player_#.PlayerWindow.Slide_#.GearSlideFocusElement.Gear_#.Name.text", "Player_#.PlayerWindow.Slide_#.GearSlideFocusElement.Gear_#.LevelUp.LevelText.Text"}},
        {G::Screen, "ui_i_EndOfMatch", {"WalletVis.Wallet.RewardTitle.Text", "WalletVis.Wallet.Koins.Delta.plusText", "WalletVis.Wallet.Souls.Delta.plusText", "WalletVis.Wallet.Chunks.Delta.plusText"}},
        {G::Screen, "ui_i_EndOfMatch", {"RankedMatchVis.Panel.HeaderText.Text", "RankedMatchVis.Panel.ScoreP#Text.Text", "BoxFrame.onboardingTitle.Text", "RankedMatchVis.Panel.kombatPointsHeader.Text",
            "RankedMatchVis.Panel.P#Rank.Rank.Text", "RankedMatchVis.Panel.P#Rank.Points.Text", "RankedMatchVis.Panel.P#Rank.deltaPoints.Text", "helpOverlay.bodyText.Text"}},
        {G::Screen, "ui_i_EndOfMatch", {"SkipFightsVis.Panel.HeaderText", "SkipFightsVis.Panel.SkipFights.text"}},
        {G::Screen, "ui_i_EndOfMatch", {"PlayerWindow.ButtonPromptVis.ButtonPrompt.buttonText", "PlayerWindow.TopButtonPromptVis.ButtonPrompt.buttonText"}},
        {G::Screen, "ui_i_KombatLeagueResults", {"rankUp_P1.RankUpVis.rankText.text", "rankDown_P1.RankDownVis.rankText.text"}, 1},
        {G::Screen, "ui_i_KombatLeagueResults", {"rankUp_P2.RankUpVis.rankText.text", "rankDown_P2.RankDownVis.rankText.text"}, 2},
        {G::Screen, "ui_s_EventResults", {"EventName.text", "LineItem_#.LineItemHeader.text", "LineItem_#.LineItemTitle.text", "LineItem_#.LineItemValue.text", "PointsTitle.text", "PointsValue.text",
            "SpecialUnlock.SpecialUnlockText.text", "TeamRaidScreen.RewardsTitle.text", "RewardsMain.RewardsTitle.text", "RewardItem_#.RewardItemName.text", "RewardItem_#.RewardPoints.text"}},
        {G::Screen, "ui_s_EventResults", {"ButtonCalloutMain.ButtonCallout.text"}},
        {G::Screen, "ui_s_AdvancedMatchStats", {"GridVis.Grid.HeaderText", "GridVis.Grid.DescriptionText", "Player_#.WinnerVis.Winner.Text", "Player_#.Banner.Text", "Player_#.MedallionText",
            "Player_#.attackBreakdown.titleText.Text", "Player_#.Stat_#.AttackTypeText", "Player_#.Stat_#.AttackValueText", "Player_#.DamageRatio.Title.Text", "Player_#.DamageRatio.Damage.Text",
            "DownloadingVis.Message.Text", "ErrorVis.Error.Text", "ErrorVis.Error.Prompt.Text", "ModalVis.Modal.Disabled.prompt.Text", "PromptVis.Prompt.Text"}},

        // Towers.
        {G::Screen, "ui_s_TowersMain", {"Screen.MainTitle.titleText"}},
        {G::Screen, "ui_s_TowersMain", {"Screen.MainTitle.TimerMain.TimerText.text"}},
        {G::Cursor, "ui_s_TowersMain", {"TowerInfoMain.TowerInfo.TowerName.text"}},  // the towers are models; only their name is a text
        {G::Detail, "ui_s_TowersMain", {"TowerInfo.TowerDescription.text", "TowerInfo.SpecialConditionWarningMain.SpecialConditionWarningText.text",
            "OpponentsDifficultyCharacterMain.OpponentsLabel.text", "OpponentsDifficultyCharacterMain.OpponentsText.text", "OpponentsDifficultyCharacterMain.DifficultyLabel.text",
            "OpponentsDifficultyCharacterMain.DifficultyText.text", "OpponentsDifficultyCharacterMain.CharacterLabel.text", "OpponentsDifficultyCharacterMain.CharacterText.text",
            "TowerModifiersMain.modHeader.text", "TowerModifiersMain.NoneText.text"}},
        {G::Detail, "ui_s_TowersMain", {"TowerRequirementsSub.TowerLockedMain.LockedText.text", "TowerRequirementsSub.TowerRequirementItem_#.TowerRequirementText.text"}},
        {G::Detail, "ui_s_TowersMain", {"TowerRewardsMain.TowerRewardsTitle.text", "TowerRewardsMain.TowerRewardItem_#.TowerRewardCategory.text", "TowerRewardsMain.TowerRewardItem_#.TowerRewardDescription.text"}},
        {G::Detail, "ui_s_TowersMain", {"PerformanceRewards.HighScoreLabel.text", "PerformanceRewards.HighScoreValue.text", "PerformanceRewards.RankLabel.text", "PerformanceRewards.RankValue.text",
            "PerformanceRewards.BrutalTitle.text", "PerformanceRewards.PerfRewardsTitle.text", "PerformanceRewardsNum.PerformanceRewardItem_#.PerformanceRewardItemText.text",
            "PerformanceRewards.DifficultySelectMain.DifficultySelect.DiffButtonPrompt.text", "PerformanceRewards.LeaderboardPromptVis.Prompt.Text"}},
        {G::Screen, "ui_s_TowersMain", {"TowerObjectives.ObjectivesTitle.text", "TowerObjectives.ObjectiveItem_#.ObjectiveText.text", "RewardsTitleState.RewardsTitle.text",
            "RewardsExpanded.RewardItem_#.TowerRewardCategory.text", "RewardsExpanded.RewardItem_#.TowerRewardDescription.text"}},
        {G::Screen, "ui_s_TowersMain", {"TowerSummon.PortalTitle.text", "TowerSummon.PortalSubtitle.text", "TowerSummon.PortalDescription.text", "TowerSummonObjectivesMain.ObjectivesTitle.text",
            "TowerSummonObjectives.ObjectiveItem_#.ObjectiveText.text", "TowerSummon.InteractTitle.text", "TowerSummon.InteractCost.text", "TowerSummon.InteractPrompt.text"}},
        {G::Alert, "ui_s_TowersMain", {"DonationPopupMain.Subtitle.text", "DonationPopupMain.NumKoins.text", "DonationPopupMain.NumKoinsLarge.text", "DonationPopupMain.KoinsLabel.text",
            "DonationPopupMain.KoinLabel.text", "DonationPopupMain.ConfirmPrompt.text", "DonationPopupMain.CancelPrompt.text"}, 0, true},
        {G::Screen, "ui_s_TowersMain", {"towerGroupBattle.titleText", "towerGroupBattle.groupChallengeTitleText.groupChallengeTitleText", "towerGroupBattle.groupChallengeDescText.groupChallengeDescText",
            "towerGroupBattle.healthbarText.healthbarText", "towerGroupBattle.descText", "towerGroupBattle.descText#.Text", "towerGroupBattle.taggedCallouts.Text"}},
        {G::Screen, "ui_s_TowersMain", {"RaceAgainstTime.RATTitle.text", "RaceAgainstTime.RATTimeRemaining.text", "RaceAgainstTime.RATNewDescription.text", "RaceAgainstTime.RATStaticDescription.text",
            "RaceAgainstTime.RATRewardsTitle.text", "RaceAgainstTime.RATRewardsSubtitle.text", "RATRewardItem_#.RATRewardRankTitle.text", "RATRewardItem_#.RATRewardName.text",
            "RATRewardItem_#.RATRewardDesc.text", "RATNoDataVis.NoData.Text", "RaceAgainstTime.RATNewPrompt.text"}},
        {G::Screen, "ui_s_TowersMain", {"RATLeaderboard.RowSelf.RankText.Text", "RATLeaderboard.RowSelf.ScoreText.Text"}},  // own_rank in the reader
        {G::Screen, "ui_s_TowersMain", {"LeaderboardDownloadingVis.Message.DownloadingText"}},
        {G::Detail, "ui_s_TowersMain", {"RATLeaderboard.RATLeaderboardPromptVis.Prompt.Text"}},
        {G::Screen, "ui_s_TowersMain", {"RaceAgainstTimeVis.RAT.ratTimerText.titlePromptText"}},
        {G::Alert, "ui_s_TowersMain", {"rewardWindowVis.rewardsHeader.Text", "rewardWindowVis.rewardDescription.Text", "rewardWindowVis.acceptPrompt.text"}, 0, true},
        {G::Screen, "ui_s_TowersMain", {"RaceAgainstTimeVis.RAT.kompleted.descText", "RaceAgainstTimeVis.RAT.kompleted.numberText", "RaceAgainstTimeVis.RAT.score.descText", "RaceAgainstTimeVis.RAT.score.numberText",
            "RaceAgainstTimeVis.RAT.percentComplete.descText", "RaceAgainstTimeVis.RAT.percentComplete.numberText"}},
        {G::Screen, "ui_s_TowersLadderProgress", {"OpponentPanel.ModifiersMain.nameContainer.bigName.text", "OpponentPanel.ModifiersMain.nameContainer.smallName.text",
            "nameContainer.DragonChallengeMain.DragonChallengeDescription.text", "ModifierItem_#.ModifierItemName.text", "ModifierItem_#.ModifierItemDescription.text", "ModifierItem_#.modType.modTypeText.text",
            "ModifierItem_#.modType.modDmg.text"}},
        {G::Screen, "ui_s_TowersLadderProgress", {"ConsumablesMain.ConsumableItem_#.ConsumableItemName.text", "ConsumablesMain.ConsumableItem_#.ConsumableItemDescription.text", "ConsumablesMain.ConsumableItem_#.modType.modTypeText.text",
            "ConsumablesMain.ConsumableItem_#.modType.modDmg.text", "ConsumablesMain.panelTop.ConsumableCallout.text"}},
        {G::Screen, "ui_s_TowersLadderProgress", {"panelTop.RecommendedMain.RecommendedTitle.text", "panelTop.RecommendedMain.RecommendedItem_#.RecommendedItemCount.text"}},
        {G::Screen, "ui_s_TowersLadderProgress", {"quitTowerPrompt.quitTowerText.text"}},
        {G::Screen, "ui_i_TestYourLuck", {"modifierList#.modeHeader.Text", "modifierList#.modifier#.modName.text", "modifierList#.modifier#.modDesc.text"}},

        // Konsumables, also in the Krypt and before a tower: pictures, and beside them what the one under the cursor is.
        {G::Screen, "*", {"InventoryModuleMain.InventoryTitle.text", "InventoryModuleMain.InventorySubtitle.text", "InventoryModuleMain.InventoryDescription.text"}},
        {G::Detail, "*", {"InventoryPreview.PreviewItemName.text", "InventoryPreview.PreviewItemCount.text", "InventoryPreview.PreviewItemDescription.text", "InventoryPreview.PreviewModType.modTypeText.text", "InventoryPreview.PreviewModType.modDmg.text",
            "InventoryModuleMain.InventoryLockedReason.InventoryLockedReasonText.text"}},
        {G::Detail, "*", {"InventoryModuleMain.InventoryPrimaryPrompts.text", "InventoryModuleMain.InventorySecondaryPrompts.text"}},
        {G::Screen, "*", {"PortalKeyPanelMain.PortalTitle.text", "PortalKeyPanelMain.PortalDescription.text", "PortalKeyPanelMain.ObjectivesMain.ObjectivesTitle.text",
            "PortalKeyPanelMain.ObjectivesMain.ObjectiveItem_#.ObjectiveText.text"}},
        {G::Screen, "*", {"ForgePanelMain.SelectedForgeItem_#.SelectedItemName.text", "ForgePanelMain.ForgeCostLabel.text", "ForgePanelMain.ForgeCostNum.text", "ForgePanelMain.ForgeCostDescription.text",
            "ForgePanelMain.ForgeFailed.text"}},

        // The Krypt.
        {G::Screen, "ui_kr_HUD", {"TimeLocationMain.TimeLocation.KryptLocationLabel.text"}},
        {G::Screen, "ui_kr_HUD", {"BlindfoldPromptVis.PromptText.text"}},
        {G::Screen, "ui_kr_HUD", {"RewardsSlideouts.Slide_#.SlideoutVis.TitleText"}},
        {G::Alert, "ui_kr_HUD", {"DonationPopupMain.Title.text", "DonationPopupMain.Subtitle.text", "DonationPopupMain.Description.text", "DonationPopupMain.NumKoins.text", "DonationPopupMain.KoinsLabel.text",
            "DonationPopupMain.KoinLabel.text", "DonationPopupMain.ConfirmPrompt.text", "DonationPopupMain.CancelPrompt.text"}, 0, true},
        {G::Alert, "ui_kr_HUD", {"ChestResetPopupMain.Title.text", "ChestResetPopupMain.Subtitle.text", "ChestResetPopupMain.Description.text", "ChestResetPopupMain.NumChests.text",
            "ChestResetPopupMain.ChestLabel.text", "ChestResetPopupMain.Cost.text", "ChestResetPopupMain.ConfirmPrompt.text", "ChestResetPopupMain.CancelPrompt.text"}, 0, true},
        {G::Screen, "ui_kr_HUD", {"KollectorStoreMain.Title.text", "KollectorStoreMain.Subtitle.text", "KollectorStoreMain.Description.text"}},
        {G::Detail, "ui_kr_HUD", {"KollectorStoreMain.PreviewItemName.text", "KollectorStoreMain.PreviewItemDescription.text", "KollectorStoreMain.PreviewCostLabel.text", "KollectorStoreMain.PreviewCost.text",
            "KollectorStoreMain.CostItemMain.CostItemName.text"}},
        {G::Detail, "ui_kr_HUD", {"KollectorStoreMain.ConfirmPrompt.text", "KollectorStoreMain.CancelPrompt.text"}},
        {G::Screen, "ui_kr_World", {"Prompt_#.BasicPopupMsgMain.SpecialText.TitleText", "Prompt_#.BasicPopupMsgMain.SpecialText.DescriptionText", "Prompt_#.BasicPopupMsgMain.msgText.Text",
            "Prompt_#.ButtonHoldMeter.buttonText.Text", "Prompt_#.currencyText.Text"}},

        // Kollection, store, Kombat Kard.
        {G::Screen, "ui_s_KollectionHUBDetails", {"PanelVis.Panel.CategoryHeaderText"}},
        {G::Screen, "ui_s_KollectionHUBDetails", {"GalleryPanel.GalleryTitle.text", "GalleryPanel.GalleryCountMain.GalleryCountText.text", "GalleryPanel.GalleryFullscreenCallout.text"}},
        {G::Detail, "ui_s_KombatFeedModal", {"premiumShop.page.title.Text", "premiumShop.page.body.Text", "PurchaseRow#.row.Price.CurrencyText.text", "PurchaseRow#.row.Price.DiscountText.text",
            "PurchaseRow#.row.ButtonPrompt.buttonText", "store.info.body.Text", "store.info.scrollText.scrollText", "store.info.purchaseText.purchaseText"}},
        {G::Screen, "ui_s_KombatFeedModal", {"store.catVis.category.Text"}},
        {G::Alert, "ui_s_KombatFeedModal", {"quantitySelect.popup.Subtitle.text", "quantitySelect.popup.NumPurchased.text"}, 0, true},
        {G::Detail, "ui_s_KombatFeedModal", {"PurchaseQuantityPrompt.row.ButtonPrompt.buttonText"}},
        {G::Alert, "ui_s_KombatFeedModal", {"msgBox.msg.titleText", "msgBox.msg.buttonPrompt.prompt.Text"}, 0, true},
        {G::Screen, "ui_s_KombatFeedModal", {"previewVis.preview.billboard.titleText", "previewVis.preview.billboard.descText"}},  // beside it only "STORE" and its button, seen before the store is opened
        {G::Screen, "ui_s_StorePopup", {"base.header.Text", "store.catVis.category.Text"}},
        {G::Detail, "ui_s_StorePopup", {"store.info.body.Text", "store.info.scrollText.scrollText", "store.info.purchaseText.purchaseText"}},
        {G::Alert, "ui_s_StorePopup", {"msgBox.msg.titleText", "msgBox.msg.buttonPrompt.prompt.Text"}, 0, true},
        {G::Screen, "ui_s_KombatKardModule", {"module.headerText.Text"}},
        {G::Screen, "ui_s_KombatKardModule", {"battlePass.page.title.Text", "battlePass.page.desc.Text", "battlePass.page.timer.Text", "battlePass.page.tierInfo.titleText", "battlePass.page.tierInfo.progressText"}},
        {G::Detail, "ui_s_KombatKardModule", {"battlePass.page.challenges.challenge#.challenge.desc.Text", "battlePass.page.challenges.challenge#.challenge.percentText", "battlePass.page.challenges.challenge#.challenge.rewardText"}},
        {G::Screen, "ui_s_KombatKardModule", {"dailychallenges.header.Text", "dailychallenges.Description.Text", "dailychallenges.grid.goal#.focusElement.inactive.Text"}},
        {G::Screen, "ui_s_KombatKardModule", {"questsVis.page.aiFighter.header.Text", "questsVis.page.aiFighter.Description.Text", "questsVis.page.aiFighter.ftue.Text", "aiFighter.rewards.defending.title.Text",
            "aiFighter.rewards.defending.desc#.Text", "aiFighter.rewards.attacking.title.Text", "aiFighter.rewards.attacking.desc#.Text"}},
        {G::Screen, "ui_s_KombatKardModule", {"questsVis.page.RaceAgainstTime.header.Text", "questsVis.page.RaceAgainstTime.Description.Text", "questsVis.page.RaceAgainstTime.ftue.Text",
            "RaceAgainstTime.Score#.headerText", "RaceAgainstTime.Score#.scoreText"}},
        {G::Detail, "ui_s_KombatKardModule", {"notificationsVis.page.details.MessageTitle", "notificationsVis.page.details.mainBody#.Text", "notificationsVis.page.details.navText.Text"}},
        {G::Screen, "ui_s_KombatKardModule", {"module.customizePrompt.Text"}},
        {G::Screen, "ui_s_KombatKardModule", {"notificationsVis.page.msgBox.Text", "ModalPromptTexts.nameText", "ModalPromptTexts.buttonText"}},
        {G::Detail, "ui_s_KombatKard*", {"detailsPanel.PromptVis.Prompt.ButtonPromptText", "MRData.PromptVis.Prompt.ButtonPromptText", "CharGrid.GridPromptVis.ButtonPromptText.text", "OptionsPopupVis.Grid.OptionsPrompt.Text"}},
        // One fighter online: opened with a button from the list of fighters.
        {G::Screen, "ui_s_KombatKard*", {"ActiveStatsVis.StatsBox.GridTitle.Text", "ActiveStatsVis.StatsBox.Attacking.text", "DamageRatioAttacking.HelperText", "DamageRatioAttacking.DamageRatio.Text",
            "ActiveStatsVis.StatsBox.HelperTextAttacking", "ActiveStatsVis.StatsBox.Attacking_#.AttackTypeText", "ActiveStatsVis.StatsBox.Attacking_#.AttackValueText",
            "ActiveStatsVis.StatsBox.Defending.text", "DamageRatioDefending.HelperText", "DamageRatioDefending.DamageRatio.Text", "ActiveStatsVis.StatsBox.HelperTextDefending",
            "ActiveStatsVis.StatsBox.Defending_#.AttackTypeText", "ActiveStatsVis.StatsBox.Defending_#.AttackValueText", "StatsBox.StatsPromptVis.ButtonPromptText.text"}},
        {G::Detail, "ui_s_KombatKardModule", {"customizeVis.window.desc.Text"}},
        {G::Screen, "ui_s_KombatKard*", {"grid.ErrorVis.Error.Text", "KareerStatsDownloadingVis.Message.Text"}},
        {G::Detail, "ui_k_KombatKard", {"StatTextInterface.Cell_#.FocusElement.title.TitleText", "StatTextInterface.Cell_#.FocusElement.value.ValueText"}},
        {G::Detail, "ui_k_KombatKard", {"progressChallenge#.challengeTitle.text", "progressChallenge#.challengeDesc.text", "progressChallenge#.progNum.text", "progressChallenge#.rewardDesc.text"}},
        {G::Detail, "ui_k_KombatKard", {"CharacterHistory_#.rank.RankText", "CharacterHistory_#.character.CharacterNameText", "CharacterHistory_#.wins.WinsText", "CharacterHistory_#.losses.LossesText",
            "CharacterHistory_#.winPercent.WinPercentText"}},
        {G::Screen, "ui_k_KombatKard", {"ProgressPageElementsInterface.TitleTextElement.Text", "PlayersPageElementsInterface.TitleTextElement.Text", "HistoryPageElementsInterface.TitleTextElement.Text"}},
        {G::Alert, "ui_k_KombatKard", {"savePrompt.msg.text", "savePrompt.prompt.text"}, 0, true},
        {G::Screen, "ui_k_KombatKard", {"CustomizePageElementsInterface.warning.msg.Text"}},

        // Practice and the move list.
        {G::Detail, "ui_i_movelist", {"AdditionalInfoTextBox.text"}},
        {G::Screen, "ui_i_movelist", {"MoveListBaseLayer.Elements.CharText.Text", "MoveListBaseLayer.Elements.moveTaggingCallout.text", "MoveListBaseLayer.Elements.taggedText.Text"}},
        {G::Screen, "ui_i_movelist", {"QuickMoveListBaseLayer.Elements.headerText.Text", "QuickMoveListBaseLayer.Elements.headerHelp.Text", "QuickMovesLeftLayer.Header", "QuickMovesLeftLayer.Cell_#.FocusElement.FocusText0.Text",
            "QuickMovesLeftLayer.Cell_#.FocusElement.FocusText1.Text", "QuickMovesLeftLayer.Cell_#.FocusElement.FocusText2.Text", "QuickMovesLeftLayer.Cell_#.FocusElement.FocusText3.Text",
            "QuickMovesLeftLayer.Cell_#.FocusElement.FocusText4.Text", "QuickMovesLeftLayer.Cell_#.FocusElement.FocusText5.Text"}},
        {G::Screen, "ui_i_movelist", {"QuickMovesRightLayer.Header", "QuickMovesRightLayer.Cell_#.FocusElement.FocusText0.Text", "QuickMovesRightLayer.Cell_#.FocusElement.FocusText1.Text",
            "QuickMovesRightLayer.Cell_#.FocusElement.FocusText2.Text", "QuickMovesRightLayer.Cell_#.FocusElement.FocusText3.Text", "QuickMovesRightLayer.Cell_#.FocusElement.FocusText4.Text",
            "QuickMovesRightLayer.Cell_#.FocusElement.FocusText5.Text"}},
        // Its title is the line of the pause menu that opens it.
        {G::Screen, "ui_i_PauseLoadout", {"base.P1_Name.Text", "base.P1_Panel.title.Text", "base.P1_Panel.ability#.abilityName.Text", "base.P1_Panel.ability#.abilityInputs.Text", "base.P1_Panel.ability#.abilityDesc.Text",
            "base.P1_Panel.ability#.emptySlotDesc.Text"}, 1},
        {G::Screen, "ui_i_PauseLoadout", {"base.P2_Name.Text", "base.P2_Panel.title.Text", "base.P2_Panel.ability#.abilityName.Text", "base.P2_Panel.ability#.abilityInputs.Text", "base.P2_Panel.ability#.abilityDesc.Text",
            "base.P2_Panel.ability#.emptySlotDesc.Text"}, 2},
        {G::Detail, "ui_i_PracticeOptions", {"recordOptions.HelpText"}},
        {G::Screen, "ui_i_PracticeHUD", {"QuickAIOptionsVis.QuickAIOptions.Prompt.text"}},
        {G::Screen, "ui_i_PracticeHUD", {"MoveRecordingInfoBox.RecordingItem_#.RecordingItemText.text", "MoveRecordingInfoBox.CenterPiece.AutoText.text", "MoveRecordingInfoBox.CenterPiece.RightStickText.text"}},
        {G::Screen, "ui_i_Recorder", {"recorder.navText.text"}},
        {G::Screen, "ui_i_MatchPlayback", {"BaseScreen.Elements.BottomMessage.text"}},

        // Online.
        {G::Screen, "ui_o_Connecting", {"connecting.mainText.text", "connecting.buttons.nav.text"}},
        {G::Screen, "ui_o_Connecting", {"looking.mainText.text", "looking.matchType.Text", "looking.searchingBox.tickerText.Text", "looking.helpText.text"}},
        {G::Alert, "ui_o_Connecting", {"looking.foundPopup.popupTitleText", "playerBoxP2.stats.WinLossLabel", "playerBoxP2.stats.WinLoss", "playerBoxP2.stats.MatchUpLabel", "playerBoxP2.stats.MatchUp", "NemesisRewardItem.reward.RewardTitle.Text", "NemesisRewardItem.reward.RewardCategory.text", "NemesisRewardItem.reward.RewardDesc.text",
            "connectionDetails.connectionTypeTitle.Text", "connectionDetails.connectionQualityTitle.Text", "connectionDetails.ping.pingTextWrapper.Text", "connectionDetails.connectStatusText.Text",
            "connectionDetails.benchmarkTypeTitle.Text", "rankGroup.P#RankTitle", "P#AtStakeVis.stakes.rankChange.rankStakeTypeText.Text", "P#AtStakeVis.stakes.rankChange.atStakeText", "P#AtStakeVis.stakes.rankChange.rankText",
            "foundPopup.disconnectWarning.taggedCallouts.Text", "foundPopup.buttons.taggedCallouts.Text"}},
        {G::Screen, "ui_s_ConnectionStatus", {"baseScreen.titleModule.title.Text", "baseScreen.globalInfo.cell_#.state.Text", "baseScreen.playerInfo#.cell_#.state.Text", "baseScreen.buttonPrompt.buttonText.Text"}},
        {G::Screen, "ui_o_HubDetails", {"seriesPanel.seriesTitleVis.seriesText", "seriesPanel.unavailableHeader.headerText", "rankMeterVis.rankMeter.curRank", "rankMeterVis.rankMeter.curValTitle", "rankMeterVis.rankMeter.curValText",
            "rankMeterVis.rankMeter.nextRank", "rankMeterVis.rankMeter.endValText", "rankMeterVis.pendingKPMsg.Text", "seriesChallengeHeaderVis.headerText", "dailyChallengeHeader.headerText",
            "RewardsList.Reward#.challengeDesc.Text", "RewardsList.Reward#.progressText.Text", "RewardsList.Reward#.rewardCategory.Text", "RewardsList.Reward#.rewardDesc.Text", "seriesPanel.rewardButton.Text", "seriesPanel.buttonCallout.text"}},
        {G::Screen, "ui_o_HubDetails", {"settingsState.title.Text", "settingsState.desc.Text", "settingsState.buttonPrompt.Text", "compToggleVis.toggle.title.Text", "compToggleVis.toggle.toggle#.desc.Text",
            "compToggleVis.toggle.toggle#.prompt.Text", "compToggleVis.toggle.button#.Text"}},
        {G::Screen, "ui_o_HubDetails", {"seriesPanel.discordMatchmakingDesc.Text", "seriesPanel.discordPrompt.Text", "discord.discordMatchmakingDesc.Text", "discord.discordPrompt.Text"}},
        {G::Screen, "ui_o_HubDetails", {"streakInfo.TitleStreakCurrent.text", "streakInfo.CurrentStreakValue.text", "streakInfo.TitleStreakNext.text", "streakInfo.NextBonusValue.text", "streakInfo.StreakBonusDescriptors.text"}},
        {G::Alert, "ui_o_HubDetails", {"seriesInfoPopup.popupPanel.popupTitleText", "popupPanel.rankRewardsDescText", "popupPanel.highTierTitleText", "popupPanel.midTierTitleText", "popupPanel.lowTierTitleText",
            "popupPanel.rankNameText#.rankName.Text", "popupPanel.rewardDetails#.reward#.categoryText.Text", "popupPanel.rewardDetails#.reward#.descText.Text", "popupPanel.tierReward#.descText", "popupPanel.ModArtTitleText", "popupPanel.ModArtDescText", "popupPanel.taggedCallouts.Text"}},
        {G::Alert, "ui_o_HubDetails", {"seriesStartVis.mainPanel.titleText", "seriesStartVis.mainPanel.themeText", "mainPanel.challengesTitle", "mainPanel.challenge#.challengeDesc.Text", "mainPanel.challenge#.progressText.Text",
            "mainPanel.challenge#.rewardCategory.Text", "mainPanel.challenge#.rewardDesc.Text", "mainPanel.rewardsTitle", "mainPanel.coinRewardText", "mainPanel.taggedCallouts.Text"}},
        {G::Screen, "ui_o_ConnectingOverlay", {"match#.titleCallOutText#.text", "match#.callOutText#.text", "match#.TextBox#.text", "match#.kpTextCallOutPos.kpTextCallOut.text", "match#.buttonContainer.buttons.text"}},
        {G::Screen, "ui_o_ChatLobby", {"RoomListInterfaceElement.onlineTitle.text"}},
        {G::Screen, "ui_o_ChatLobbyTop", {"roomText.CurrentRoomNameTextElement", "playerCount.PlayerCountTextElement", "roomSort.sortText", "MultiSelectInterfaceElement.inviteHeader.text", "PlayerListOptionsGridSelectElement.title.text"}},
        {G::Screen, "ui_o_ChatLobbyTop", {"invitesVis.inviteLabel.text", "invitesVis.inviteCount.text"}},
        {G::Screen, "ui_o_Leaderboards", {"RowGridNav.RowSelf.RowType.RankText.Text", "RowGridNav.RowSelf.RowType.RowText_#.Text", "RowGridNav.RowSelf.RowType.WideRowText_0.Text"}},  // own_rank
        {G::Screen, "ui_o_Leaderboards", {"LeaderboardTitle.Title.Text", "SubTitleVis.SubTitle.Text", "NoDataVis.mainText.text"}},
        // The ticker (onlineMainMenu.panel.news) changes for ever; F3 reads it.
        {G::Screen, "ui_o_MainMenu", {"factionChallenges.challenge#.summary.color.Text"}},
        {G::Screen, "ui_o_Curtain", {"Player#CharacterNameElement.TextElement.Text", "PromptAnimElement.PromptElement.PromptTextElement.Text"}},
        {G::Screen, "ui_o_Theater", {"topText.pos.centerText.text", "topText.pos.leftDetailTitle.text", "topText.pos.leftDetailDesc.text", "topText.pos.rightDetailTitle.text",
            "topText.pos.rightDetailDesc.text", "topText.pos.leftDetailTitleVert.text", "topText.pos.leftDetailDescVert.text", "topText.pos.rightDetailTitleVert.text", "topText.pos.rightDetailDescVert.text",
            "topText.pos.respectTitle.text", "topText.pos.respectDesc.text", "topText.pos.respectTitleVert.text", "topText.pos.respectDescVert.text"}},
        {G::Screen, "ui_o_Theater", {"groupBattlePlayerSlots.bossGroup.bossName.Text"}},
        {G::Screen, "ui_o_Theater", {"totalRespect.totalHeader.text", "totalRespect.totalVal.text", "totalRespect.unlockItem.emojiText.Text"}},
        {G::Alert, "ui_o_Theater", {"matchResultsBetPopup.title.Text"}},
        {G::Screen, "ui_s_ReportPlayer", {"ScreenMain.Title.text", "ScreenMain.Description.text", "ScreenMain.CommentPrompt.text", "ScreenMain.CommentOptionalText.text", "ScreenMain.MainPrompt.text"}},
        {G::Screen, "ui_s_ReportPlayer", {"ScreenVis.ReportSentText.text"}},

        // AI battles.
        {G::Screen, "ui_s_AIF_BattleLog", {"BaseGridSelect.TextVis.MainText", "Defending_NoMatchesVis.Defending_NoMatches.Text", "Attacking_NoMatchesVis.Attacking_NoMatches.Text"}},
        {G::Screen, "ui_s_AIF_EndMatch", {"playerTeam.WinnerTextVis.WinnerText.Text", "EndScreenVis.PromptTextVis.Text"}, 1},
        {G::Screen, "ui_s_AIF_EndMatch", {"opponentTeam.WinnerTextVis.WinnerText.Text"}, 2},
        {G::Screen, "ui_s_AIF_BattleLog", {"AttackingGrid.RewardsTextVis.Text", "DefendingGrid.RewardsTextVis.Text"}},
        {G::Screen, "ui_s_AIF_SelectOpponent", {"BaseGridSelect.titleText.Text"}},
        {G::Detail, "ui_s_AIF_HUBDetails", {"mainPanel.fighterTeam.SelectTeamTitle", "mainPanel.fighterTeam.statBox.helpTextVis.text"}},
        {G::Screen, "ui_s_AIF_HUBDetails", {"mainPanel.title.Text", "rewards.defending.title.Text", "rewards.defending.desc#.Text", "rewards.attacking.title.Text", "rewards.attacking.desc#.Text", "mainPanel.buttonVis.prompt.Text"}},

        // Story.
        {G::Screen, "ui_s_ChapterTitles", {"ChapterTitle.num.text", "ChapterTitle.title.text"}},
        {G::Screen, "ui_s_ChapterTitles", {"TitleCardPos.TitleCard_Center.title.text", "TitleCardPos.TitleCard_Left.title.text", "TitleCardPos.TitleCard_Right.title.text",
            "TitleCardPos.TitleCard_CenterBig.title.text", "TitleCardPos.TitleCard_Subtitle.title.text"}},
        {G::Screen, "ui_s_ChapterTitles", {"loadingText.anim.text"}},
        {G::Screen, "ui_s_StoryHUBDetails", {"details.title.Text"}},
        {G::Screen, "ui_s_StoryHUBDetails", {"details.prompt.Text"}},
        // The names first: there are only seconds to choose.
        {G::Alert, "ui_s_StoryQTE", {"leftPlayerNameTransitions.leftPlayerName.Text", "rightPlayerNameTransitions.rightPlayerName.Text", "messageVis.messageText.Text"}},

        // Kustomize: a fighter's variations, gear, abilities, augments. gear.cpp has the items themselves.
        {G::Detail, "ui_s_GearAIFighter", {"ManagementAttributePreview.PreviewName.text", "ManagementAttributePreview.PreviewDescription.text", "ManagementAttributePreview.HelperText.text"}},
        {G::Detail, "ui_s_GearAIFighter", {"AIFighterManagement.ManagementUsedText.text"}},
        {G::Screen, "ui_s_GearAIFighter", {"ManagementPresets.PresetsTitle.text", "ManagementPresets.HelperText.text"}},
        {G::Detail, "ui_s_GearAugments", {"CurrentAugment.AugmentMode.Text", "CurrentAugment.AugmentDescription.text", "CurrentAugment.AugmentEquippedVis.Equipped.Text", "CurrentAugment.EquippedLabelVis.EquippedAugmentLabel.text",
            "AlreadyEquippedVis.AlreadyEquippedTitle.text", "AlreadyEquippedVis.AlreadyEquippedGears.AlreadyEquippedGear_#.ItemName.text"}},
        {G::Detail, "ui_s_GearAugments", {"AugmentCommandVis_#.AugmentCommand.ButtonPrompt.buttonText", "AugmentCommandVis_#.AugmentCommand.Price.sellText", "AugmentCommandVis_#.AugmentCommand.Price.priceText",
            "AugmentCommandVis_#.AugmentCommand.AugmentQuantity.quantityText", "AugmentCommandVis_#.AugmentCommand.QuantityDesc"}},
        {G::Detail, "ui_s_GearAugments", {"AssignedAugmentsGrid.HelperText.Text"}},
        {G::Alert, "ui_s_GearAugments", {"AugmentSellVis.AugmentSell.amountText"}},
        {G::Alert, "ui_s_GearAugments", {"CurrentAugment.Warning.msg.text", "AugmentCommand.WarningMessage.Text"}},
        {G::Alert, "ui_s_GearAugmentsPopup", {"AugmentsPopupMain.AugmentsPopupTitle.text", "AugmentsPopupMain.AugmentsPopupDescription.text", "AugmentsPopupMain.AugmentsPopupWarning.WarningText.text",
            "AugmentsPopupMain.CostLabel.text", "AugmentsPopupMain.CostNum.text", "AugmentsPopupMain.ConfirmPrompt.text", "AugmentsPopupMain.CancelPrompt.text"}},
        {G::Alert, "ui_s_GearAugmentsPopup", {"AugmentsPopupActionDone.msgText.text"}},
        {G::Alert, "ui_s_GearAugmentsSocketChangePopup", {"SocketChangePopupMain.PopupTitle.text"}},
        {G::Detail, "ui_s_GearAugmentsSocketChangePopup", {"SocketChangePopupMain.SocketTypeDescription.text", "ConfirmVis.CostLabel.text", "ConfirmVis.CostNumVis.CostNum.text", "ConfirmVis.CostIcon.text", "ConfirmVis.ConfirmPrompt.text", "SocketChangePopupMain.CancelPrompt.text"}},
        {G::Alert, "ui_s_GearAugmentsSocketChangePopup", {"SocketChangePopupMain.PopupActionText.text"}},
        {G::Alert, "ui_s_GearBundlePopup", {"ScreenMain.BundleTitle.text", "ScreenMain.BundleDescription.text", "ScreenMain.PopupText.text", "BundleCostMain.OriginalCost.text", "BundleCostMain.ActualCost.text",
            "BundleCostMain.PremiumCurrencyText.text", "ScreenMain.ButtonCallouts.text"}},
        {G::Alert, "ui_s_GearTabs", {"AugmentFTUEPopup.TitleText", "AugmentFTUEPopup.gearCard.centerFTUEhelpText.text", "AugmentFTUEPopup.augmentSockets.centerFTUEhelpText.text",
            "AugmentFTUEPopup.augmentDetails.centerFTUEhelpText.text", "AugmentFTUEPopup.CalloutText"}},
        {G::Alert, "ui_s_GearTabs", {"Screen.TopWarning.WarningText.text", "Screen.TournamentTopWarning.WarningText.text", "Tab.ActiveAbility.FocusElement.Warning.msg.text"}},
        {G::Detail, "ui_s_GearTabs", {"Tab.ActiveAbility.FocusElement.ItemText.text", "Tab.ActiveAbility.FocusElement.ContentVis.AbilityDescription.text", "Tab.ActiveAbility.FocusElement.ContentVis.MoveData.MoveDataButtonsText.text",
            "Tab.ActiveAbility.FocusElement.ContentVis.MoveDataButtonsText.text", "Tab.ActiveAbility.FocusElement.ContentVis.ReqDescription.text", "Tab.ActiveAbility.FocusElement.SlotCost.warningText.Text"}},
        {G::Screen, "ui_s_GearLoadout", {"GearHelpVis.panel.FirstTimePopupTitle.text", "GearHelpVis.panel.HelpGear.Title", "GearHelpVis.panel.HelpGear.Desc", "GearHelpVis.panel.HelpKosmetics.Title", "GearHelpVis.panel.HelpKosmetics.Desc",
            "GearHelpVis.panel.HelpAbilities.Title", "GearHelpVis.panel.HelpAbilities.Desc", "GearHelpVis.panel.HelpAIAttribute.Title", "GearHelpVis.panel.HelpAIAttribute.Desc", "GearHelpVis.panel.FirstTimeButtonCallouts.text"}},
        {G::Detail, "ui_s_GearLoadout", {"RenamePopupMain.editDescText", "RenamePopupMain.EditCallout.text", "RenamePopupMain.BottomCallouts.text"}},
        {G::Detail, "ui_s_GearLoadout", {"lodaoutPanel.buttonCallouts.calloutText"}},
        {G::Screen, "ui_s_GearPhotoMode", {"PhotoMode.ControlsVis.Controls.text"}},

        // Settings and the rest.
        {G::Detail, "ui_s_Options", {"Tooltip.tooltipStop.description.text"}},
        {G::Detail, "ui_s_QlocOptions", {"Tooltip.tooltipStop.description.text"}},
        {G::Screen, "ui_s_QlocOptions", {"BaseOptionsScreenHalf2.PressStart.PressStartText"}},
        {G::Detail, "ui_s_OptionsModule", {"optionsVis.options.infoText.Text"}},
        {G::Screen, "ui_s_OptionsModule", {"optionsVis.options.header.Text"}},
        {G::Screen, "ui_s_Brightness", {"BaseBrightnessInterface.frameBG.Title.Text", "HDRCalibrationVis.page.helpText"}},
        {G::Detail, "ui_s_Brightness", {"HDRCalibrationVis.page.currentValue"}},
        {G::Detail, "ui_s_QlocControllerConfig", {"Tooltip.tooltipStop.description.text"}},
        // "Press Select to edit custom preset", and what stands there while it is edited.
        {G::Screen, "ui_s_QlocControllerConfig", {"Elements.LineItem_10.FocusElement.PrimaryText.Text"}},
        {G::Screen, "ui_s_ControllerConfig", {"Elements.LineItem_9.FocusElement.PrimaryText.Text"}},
        {G::Alert, "ui_s_ControllerConfig", {"savePrompt.msg.text", "savePrompt.prompt.text"}, 0, true},
        {G::Alert, "ui_s_QlocControllerConfig", {"savePrompt.msg.text", "savePrompt.prompt.text"}, 0, true},
        {G::Screen, "ui_s_LegalDocumentViewer", {"LegalDocViewer.Header.TitleTextElement.statsTitle.Text", "LegalDocViewer.TextWindow.InstructionsText.Text", "LegalDocViewer.NavButtonsElement.ButtonText.Text"}},
        {G::Alert, "ui_s_LegalDocumentViewer", {"emailPopUp.Header.TitleTextElement.statsTitle.Text", "emailPopUp.TextWindow.subscribeText.Text", "emailPopUp.NavButtonsElement.ButtonText.Text"}},
        {G::Screen, "ui_c_LoadScreen", {"textOnlyTip.tipVis.tipText.Text", "controllerTip.tipVis.title.Text"}},
        {G::Screen, "ui_c_LoadScreen", {"statusMsgVis.msgText.msgText"}},
        {G::Screen, "ui_c_LoadScreen", {"summery.P1_Panel.title.Text", "summery.P1_Panel.ability#.abilityName.Text", "summery.P1_Panel.ability#.abilityInputs.Text"}, 1},
        {G::Screen, "ui_c_LoadScreen", {"summery.P2_Panel.title.Text", "summery.P2_Panel.ability#.abilityName.Text", "summery.P2_Panel.ability#.abilityInputs.Text"}, 2},

        // What the buttons do, after everything else about an item. button_line.cpp has the same list and the rules.
        {G::Detail, "ui_i_PracticeOptions", {"aiOptions.navText.text", "practiceOptions.navText.text", "recordOptions.navText.text"}},
        {G::Detail, "ui_ps_ArenaSelect", {"grid.navButtons.Text"}},
        {G::Detail, "ui_s_ArenaFilter", {"arenaFilter.buttonPrompts.Text"}},
        {G::Detail, "ui_s_AIF_SelectOpponent", {"BaseGridSelect.Elements.GridSelectInterface.PromptTextVis.Text"}},
        {G::Detail, "ui_s_AIF_BattleLog", {"BaseGridSelect.TextVis.ScreenTextVis.PromptTextVis.PromptText.Text"}},
        {G::Detail, "ui_o_Leaderboards", {"Leaderboard.ButtonBank.ButtonText.Text"}},
        {G::Detail, "ui_k_KombatKard", {"BaseElements.NavButtonsElement.ButtonText.Text"}},
        {G::Detail, "ui_s_QlocOptions", {"BaseOptionsScreenHalf.Elements.GridSelectInterface.navButtons.buttonText.Text"}},
        {G::Detail, "ui_s_TutorialHUBDetails", {"PanelVis.Panel.PanelType.ActiveLessonVis.Box.Prompt.PromptText"}},
        {G::Detail, "ui_s_KollectionHUBDetails", {"PanelVis.Panel.PromptVis.PromptText.text"}},
        {G::Detail, "ui_s_KombatFeedModal", {"modal.extrasVis.extras.prompt.Text"}},
        {G::Detail, "ui_s_GearAIFighter", {"AIFighterManagement.ButtonHint.Vis.text", "AIFighterManagement.ManagementUsePresetText.Vis.text"}},
        {G::Detail, "ui_s_GearTabs", {"Tab.AbilitiesList.PresetsPrompt.Text"}},
        {G::Screen, "ui_s_GearTabs", {"AbilityPresetsVis.AbilityPresets.AbilityPresetsHeader.text"}},
        {G::Screen, "ui_s_GearAugments", {"ModalPromptVis.ModalPrompt.Prompt.promptText", "ModalPromptVis.ModalPrompt.Prompt.buttonText"}},
        {G::Detail, "ui_s_OptionsModule", {"optionsVis.options.OtherOptions.Text"}},
        {G::Detail, "ui_s_KombatKardModule", {"module.questsVis.page.navTextVis.navText.Text"}},
    };
    return kGroups;
}

bool selected_is_focus(const std::string& movie, const std::string& clip) {
    return (movie == "ui_i_PracticeHUD" && has_fragment(clip, "MoveRecordingInfoBox.RecordingItem_#")) ||
           (contains(clip, "fighterTeam.") || contains(clip, "teamDetails.") ? has_fragment(clip, "Column#") : false);
}

// Panels that play focus labels for the light on their frame; the cursor is on something inside.
bool is_panel(const std::string& movie, const std::string& clip) {
    static const std::set<std::string> kPanels = {
        "ui_s_TutorialHUBDetails:PanelVis", "ui_s_KollectionHUBDetails:PanelVis", "ui_s_StoryHUBDetails:details", "ui_s_GearAugments:ScreenVis.Augments.Background", "ui_s_GearAugments:ScreenVis.Augments.AugmentManagement.Background", "ui_s_KombatFeedModal:modal.navElements.pages",
        "ui_s_ControllerConfig:BaseScreenWrapper", "ui_s_QlocControllerConfig:BaseScreenWrapper", "ui_o_ChatLobbyPlayers:BaseElementInterface.Elements.PlayerListInterfaceElement.backingWindow.focus"};
    // The header of the main menu lights up after the card; the card says it, see Reader::announce.
    if (movie == "ui_s_MainMenuModules" && has_fragment(clip, "tabVis.headerBar.header#")) return true;
    return kPanels.count(movie + ":" + clip) != 0;
}

// Parts of a line or page that take the cursor themselves while the line keeps it.
bool is_inner_item(const std::string& movie, const std::string& clip) {
    static const std::vector<std::pair<const char*, const char*>> kInner = {
        {"ui_s_ControllerConfig", "InputGrid.InputGridItem_#"}, {"ui_s_QlocControllerConfig", "InputGrid.InputGridItem_#"}, {"ui_s_KombatKard*", "detailsPanel.Akkolade_#"},
        {"ui_s_KombatKard*", "MRData.Match_#"}, {"ui_s_KombatKard*", "Grid.Option_#"}, {"ui_s_KombatKard*", "CharGrid.Char_#"}, {"ui_s_KombatKard*", "KLData.History_#"}};
    for (const auto& [name, fragment] : kInner)
        if (movie_matches(name, movie) && has_fragment(clip, fragment)) return true;
    return false;
}

namespace {
// "movie:Cells.Cell_12" as the lists write it: "movie:Cells.Cell_#".
std::string list_key(const std::string& movie, const std::string& clip) {
    std::string key = movie + ":";
    for (size_t i = 0; i < clip.size(); ++i) {
        const bool digit = clip[i] >= '0' && clip[i] <= '9';
        if (digit && key.back() == '#') continue;
        key += digit ? '#' : clip[i];
    }
    return key;
}
}  // namespace

bool starts_hidden(const std::string& movie, const std::string& clip) {
    static const std::set<std::string> kClips = {
#include "hidden_clips.inc"
    };
    return kClips.count(list_key(movie, clip)) != 0;
}

bool opens_itself(const std::string& movie, const std::string& clip) {
    // The page after a match: the log shows its parts opening inside it, and never a label of its own.
    if (movie == "ui_i_EndOfMatch" && clip == "ScreenVis") return true;
    static const std::set<std::string> kClips = {
#include "own_clips.inc"
    };
    return kClips.count(list_key(movie, clip)) != 0;
}

bool waits_for_parent(const std::string& movie, const std::string& clip) {
    static const std::set<std::string> kParts = {
#include "start_parts.inc"
    };
    return kParts.count(list_key(movie, clip)) != 0;
}

bool gone_on_label(const std::string& movie, const std::string& clip, const std::string& label, const std::string& part) {
    static const std::set<std::string> kParts = {
#include "gone_parts.inc"
    };
    // "LOCKED" is written into every fight of a story chapter once; an unlocked one only covers it.
    if (movie == "ui_s_StoryHUBDetails" && part == "locked" && label == "unlocked") return true;
    return kParts.count(list_key(movie, clip) + "|" + label + "|" + part) != 0;
}

bool is_typed(const std::string& movie, const std::string& path) {
    if (movie == "ui_i_HUD_SpeechToText") return true;  // the voice chat as text
    if (movie == "ui_s_ReportPlayer" && contains(path, "CommentText")) return true;
    for (const char* part : {"chatEntry", "ChatInterfaceElement.", "chatText", "setChatText", "inputText", "inputField", "assword", "emailVis"})
        if (contains(path, part)) return true;
    return false;
}

bool is_account_name(const std::string& movie, const std::string& path) {
    // The health bars and the boss and team names show fighters, or accounts online; either way they need not be in the log.
    if (contains(path, "Profile.Name.Text") || (movie == "ui_i_HUD_Health" && contains(path, "playerName."))) return true;
    for (const char* part : {"amertag", "amerTag", "onlineName", "layerName.playerName", "leftName.", "rightName.", "creatorName", "panel.news", "OpponentText", "PlayerName", "whoCallOut", "AkkoladeOwner"})
        if (contains(path, part) && !(movie == "ui_s_StoryQTE")) return true;
    return false;
}

bool is_ignored(const std::string& movie, const std::string& path) {
    if (movie == "ui_c_subtitles" || movie == "ui_i_GameSaveIcon" || movie == "ui_i_HUD_IgnorePause" || movie == "ui_i_InputVisualizer" || movie == "ui_d_TextList") return true;
    if (is_kard(movie) && contains(path, "title.ButtonPrompt.")) return true;  // a bare "A" on every line
    for (const char* part : {"hadow", "Shad.", "subtitles.", "BenchmarkStats", "debugMessage", "debugModule", "debugVis", "leftFocus.", "rightFocus.", "ButtonLogs", "hantomCells", "messageCHS", "gameVersionNum", "GameVersionMain"})
        if (contains(path, part)) return true;
    return false;
}

bool is_title(const std::string& movie, const std::string& path) {
    static const std::vector<std::pair<const char*, const char*>> kTitles = {
        {"ui_s_ListMenu", "menuLines.parentText.parentText.Text"}, {"ui_s_Options", "GridSelectInterface.Title.Text"}, {"ui_s_QlocOptions", "GridSelectInterface.Title.Text"},
        {"ui_s_ControllerConfig", "Elements.Title.Text"}, {"ui_s_QlocControllerConfig", "Elements.Title.Text"}, {"ui_s_MenuHub", "screen.title.Text"}, {"ui_s_MenuPassthrough", "title.titleText.text"},
        {"ui_i_PracticeOptions", "practiceOptions.Title.Text"}, {"ui_i_PracticeOptions", "aiOptions.Title.Text"}, {"ui_i_PracticeOptions", "recordOptions.Title.Text"}};
    for (const auto& [name, field] : kTitles)
        if (movie == name && has_fragment(path, field)) return true;
    return false;
}

std::string short_movie_name(const std::string& name) {
    const size_t slash = name.find_last_of("/\\");
    std::string out = slash == std::string::npos ? name : name.substr(slash + 1);
    if (const size_t dot = out.find('.'); dot != std::string::npos) out.resize(dot);
    return out;
}

std::wstring button_name(const std::wstring& token) {
    // The store banner (ui_s_Upsell) of Injustice 2 draws its buttons small and big, "[UpsS_B]"; the same movie is in this game.
    if (token.size() > 5 && (token.compare(0, 5, L"UpsS_") == 0 || token.compare(0, 5, L"UpsB_") == 0)) return button_name(token.substr(5));
    // The pictures the game draws for these tokens are named after the buttons of an Xbox pad.
    static const std::map<std::wstring, std::wstring> kNames = {
        {L"LSH", L"Left Shoulder"}, {L"RSH", L"Right Shoulder"}, {L"LTRIG", L"Left Trigger"}, {L"RTRIG", L"Right Trigger"},
        {L"L1", L"Left Shoulder"}, {L"R1", L"Right Shoulder"}, {L"L2", L"Left Trigger"}, {L"R2", L"Right Trigger"},
        {L"PS4_L1", L"L1"}, {L"PS4_R1", L"R1"}, {L"PS4_L2", L"L2"}, {L"PS4_R2", L"R2"}, {L"PS4_Select", L"Select"}, {L"PS4_Start", L"Options"},
        {L"X360_Select", L"Back"}, {L"X360_Start", L"Start"},
        {L"LThumb", L"Left Stick"}, {L"RThumb", L"Right Stick"}, {L"RThumb_LR", L"Right Stick left or right"}, {L"RThumb_UD", L"Right Stick up or down"},
        {L"LThumb_UD", L"Left Stick up or down"},
        // The attack buttons. The bare names are the pictures of a PlayStation pad ("[FP]" is drawn with "PS4_RLeft", ui_s_legal); "[A]" and its like are general.
        {L"FP", L"Square"}, {L"BP", L"Triangle"}, {L"FK", L"Cross"}, {L"BK", L"Circle"}, {L"PS4_Touch", L"Touchpad"},
        {L"PS3_FP", L"Square"}, {L"PS3_BP", L"Triangle"}, {L"PS3_FK", L"Cross"}, {L"PS3_BK", L"Circle"}, {L"PS3_Select", L"Select"}, {L"PS3_Start", L"Start"},
        {L"X360_FP", L"X"}, {L"X360_BP", L"Y"}, {L"X360_FK", L"A"}, {L"X360_BK", L"B"},
        {L"RThumbPress", L"Right Stick Click"}, {L"U", L"Up"}, {L"D", L"Down"}, {L"L", L"Left"}, {L"R", L"Right"},
        {L"m_LeftUD", L"Left Mouse Button, up or down"}, {L"m_LeftLR", L"Left Mouse Button, left or right"}, {L"m_RightUD", L"Right Mouse Button, up or down"}, {L"m_RightLR", L"Right Mouse Button, left or right"},
        {L"m_wheel", L"Mouse Wheel"}, {L"m_w_INT", L"Mouse Wheel"}, {L"m_l_INT", L"Left Mouse Button"}, {L"m_m_INT", L"Middle Mouse Button"}, {L"m_r_INT", L"Right Mouse Button"},
        {L"m_wdown_INT", L"Mouse Wheel Down"}, {L"m_wup_INT", L"Mouse Wheel Up"}, {L"m_INT", L"Mouse"},
        {L"easyFat", L"Easy Fatality"}, {L"heart", L"Hearts"}, {L"koin", L"Koins"}, {L"kombatPt", L"Kombat Points"}, {L"premium", L"Time Krystals"}, {L"skipFight", L"Skip Fight"}, {L"soul", L"Soul Fragments"},
        {L"Towards", L"Toward"}, {L"TowardsUp", L"Toward Up"}, {L"TowardsDown", L"Toward Down"}, {L"AwayUp", L"Away Up"}, {L"AwayDown", L"Away Down"},
        {L"TowardsLeft", L"Right"}, {L"TowardsRight", L"Left"}, {L"AwayLeft", L"Left"}, {L"AwayRight", L"Right"},  // the arrows drawn for them: towards, seen from the left side, is right
        {L"FPS_high", L"high"}, {L"FPS_medium", L"medium"}, {L"FPS_low", L"low"}, {L"FPS_unknown", L"unknown"},  // benchmark pictures (ui_c_buttonLib); logged "Your current benchmark result is [FPS_high]"
        {L"Koin", L"Koins"}, {L"Soul", L"Soul Fragments"}, {L"Heart", L"Hearts"}, {L"Premium", L"Time Krystals"}, {L"KombatPoint", L"Kombat Points"},
        {L"EasyFatality", L"Easy Fatality"}, {L"SkipFight", L"Skip Fight"}, {L"SkipFightS", L"Skip Fight"}, {L"XPBoost", L"XP Boost"},
        {L"ArrowAll", L"any direction"}, {L"RThumb_All", L"Right Stick"}, {L"RThumb_Press", L"Right Stick Click"}, {L"RThumb_U", L"Right Stick up"}, {L"RThumb_D", L"Right Stick down"},
        {L"RThumb_L", L"Right Stick left"}, {L"RThumb_R", L"Right Stick right"},
        {L"TutStart", L"Start"}, {L"TutR2", L"Right Trigger"}, {L"+", L"plus"}, {L"-", L"minus"}, {L",", L","},
        {L"Daily", L""}, {L"AIFighter", L""}, {L"Towers", L""},  // pictures before "DAILY CHALLENGES" and the like
        {L"xpBoost", L""},  // a picture after the words "XP BOOST"
        {L"mousewheel", L"Mouse Wheel"}, {L"MouseLeftLR", L"Left Mouse Button"}, {L"MouseRightLR", L"Right Mouse Button"}};
    if (const auto name = kNames.find(token); name != kNames.end()) return name->second;
    if (token.compare(0, 6, L"Qsmall") == 0 || token.compare(0, 6, L"Qlarge") == 0 || token.compare(0, 7, L"Qadjust") == 0) return {};  // only space
    if (token.size() > 1 && token[0] == L'!') {  // "!1Confirm": the action, for player 1
        const std::wstring action = token.substr(token.size() > 2 && std::iswdigit(token[1]) ? 2 : 1);
        return button_name(action);
    }
    // Keys carry Windows' key code in hexadecimal: "vk0D_INT" is Enter.
    if (token.size() < 4 || token.compare(0, 2, L"vk") != 0 || !std::iswxdigit(token[2]) || !std::iswxdigit(token[3])) return token;
    const unsigned key = std::stoul(token.substr(2, 2), nullptr, 16);
    static const std::map<unsigned, const wchar_t*> kKeys = {
        {0x08, L"Backspace"}, {0x09, L"Tab"}, {0x0D, L"Enter"}, {0x13, L"Pause"}, {0x14, L"Caps Lock"}, {0x1B, L"Escape"}, {0x20, L"Space"},
        {0x21, L"Page Up"}, {0x22, L"Page Down"}, {0x23, L"End"}, {0x24, L"Home"}, {0x25, L"Left Arrow"}, {0x26, L"Up Arrow"}, {0x27, L"Right Arrow"}, {0x28, L"Down Arrow"},
        {0x2C, L"Print Screen"}, {0x2D, L"Insert"}, {0x2E, L"Delete"}, {0x5B, L"Left Windows"}, {0x5D, L"Menu Key"},
        {0x6A, L"Numpad Star"}, {0x6B, L"Numpad Plus"}, {0x6D, L"Numpad Minus"}, {0x6E, L"Numpad Period"}, {0x6F, L"Numpad Slash"},
        {0x90, L"Num Lock"}, {0x91, L"Scroll Lock"}, {0xA0, L"Left Shift"}, {0xA1, L"Right Shift"}, {0xA2, L"Left Control"}, {0xA3, L"Right Control"},
        {0xA4, L"Left Alt"}, {0xA5, L"Right Alt"}, {0xBA, L"Semicolon"}, {0xBB, L"Equals"}, {0xBC, L"Comma"}, {0xBD, L"Minus"}, {0xBE, L"Period"},
        {0xBF, L"Slash"}, {0xC0, L"Tilde"}, {0xDB, L"Left Bracket"}, {0xDC, L"Backslash"}, {0xDD, L"Right Bracket"}, {0xDE, L"Apostrophe"}};
    if (const auto name = kKeys.find(key); name != kKeys.end()) return name->second;
    if ((key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z')) return std::wstring(1, static_cast<wchar_t>(key));
    if (key >= 0x60 && key <= 0x69) return L"Numpad " + std::to_wstring(key - 0x60);
    if (key >= 0x70 && key <= 0x87) return L"F" + std::to_wstring(key - 0x6F);
    return token;
}

}  // namespace mka
