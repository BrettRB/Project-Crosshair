#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "CrosshairData.h"
#include "CrosshairGame.generated.h"

/** Practice-only rules. Template game modes and maps stay independent. */
UCLASS(Blueprintable)
class PROJECT_CROSSHAIR_API ACrosshairGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ACrosshairGameMode();
 virtual void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
};

/** Owns menus even when replay playback has no possessed character. */
UCLASS()
class PROJECT_CROSSHAIR_API ACrosshairPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ACrosshairPlayerController();
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
	virtual void FlushPressedKeys() override;
	virtual void BeginPlay() override;
	virtual void UpdateRotation(float DeltaTime) override;
	/** Opens the menu at its top screen, or closes it. */
	UFUNCTION(BlueprintCallable) void ToggleMenu();
	/** Esc / B / Start: one level back. A page returns to the top screen; at the main menu it asks to exit to desktop. */
	void MenuBack();
	/** The "Exit to desktop?" popup over the main menu; ExitChoice is 0 Exit, 1 Cancel. */
	bool bExitPrompt = false;
	int32 ExitChoice = 1;
	void ChooseExit(int32 Choice);
	UPROPERTY(BlueprintReadOnly) bool bMenuOpen = false;
	/** Top screen rows: Play (Resume in a game), Customize, Settings and, in a game, Main menu or Leave match. */
	static constexpr int32 HubPlayRow = 0;
	static constexpr int32 HubCustomizeRow = 1;
	static constexpr int32 HubSettingsRow = 2;
	static constexpr int32 HubLeaveRow = 3;
	/** The tabs that belong with MenuTab: Play, Customize or Settings. */
	TArray<int32> GetTabGroup() const;
	FString GetTabGroupName() const;
	static constexpr int32 WeaponRow = 13;
	static constexpr int32 MapRow = 14;
	static constexpr int32 QuitRow = 15;
	static constexpr int32 InvertHorizontalRow = 16;
	static constexpr int32 InvertVerticalRow = 17;
	static constexpr int32 SkinRow = 18;
	static constexpr int32 WoodlandRow = 19;
	static constexpr int32 DesertRow = 20;
	static constexpr int32 CalibrationRow = 21;
	static constexpr int32 FirstReplayRow = 22;
	int32 GetFirstReplayRow() const;
	int32 GetLethalRow() const;
	int32 GetSkinCount() const;
 int32 GetClassRow() const { return GetLethalRow()+1; }
 /** Class rows from GetClassRow(): class, primary, secondary, lethal, primary attachments, secondary attachments, equip. */
 static constexpr int32 ClassRowCount=7;
 static constexpr int32 ClassAttachmentsOffset=4;
 static constexpr int32 ClassEquipOffset=6;
 int32 GetSandboxRow() const { return GetClassRow()+ClassRowCount; }
 int32 GetHomeRow() const { return GetSandboxRow()+1; }
 int32 GetImportRow() const { return GetSandboxRow()+2; }
 int32 GetBotMatchRow() const { return GetImportRow()+1; }
 /** Match rows from GetBotMatchRow(): difficulty, players, score, time, mode, map, start, host, find, then joinable LAN results. */
 static constexpr int32 MatchRowCount = 13;
 /** Graphics rows from GetGraphicsRow(): preset, ray tracing, resolution scale, detect for this PC, then the individual options (CrosshairGraphics::EOption). */
 int32 GetGraphicsRow() const { return GetBotMatchRow()+MatchRowCount; }
 static constexpr int32 GraphicsOptionRow = 4;
 static constexpr int32 GraphicsRowCount = GraphicsOptionRow+18;
 /** LAN setup rows from GetLanRow(): username, mode, map, bots, bot difficulty, bot count or team size, score, time, max players. */
 int32 GetLanRow() const { return GetGraphicsRow()+GraphicsRowCount; }
 static constexpr int32 LanRowCount = 9;
 /** Online rows from GetOnlineRow(): host, friend's code, join. The rest of the page reuses the LAN setup rows. */
 int32 GetOnlineRow() const { return GetLanRow()+LanRowCount; }
 static constexpr int32 OnlineRowCount = 3;
 /** Gunsmith rows from GetGunsmithRow(): which weapon (primary / secondary), the six attachment slots, reset. */
 int32 GetGunsmithRow() const { return GetOnlineRow()+OnlineRowCount; }
 static constexpr int32 GunsmithRowCount = 8;
 static constexpr int32 GunsmithTab = 11;
 /** 0 edits the class primary in the Gunsmith, 1 the secondary. */
 int32 GunsmithSlot=0;
 /** The class weapon open in the Gunsmith, its parts, and the weapon as they make it (cached for the stats panel). */
 UCrosshairWeaponDefinition* GetGunsmithWeapon() const;
 FCrosshairAttachments GetGunsmithAttachments() const;
 const UCrosshairWeaponDefinition* GetGunsmithPreview() const;
 /** A weapon model's name, e.g. \"DSR-50\", from its type and model index. */
 FString GetModelName(int32 Type,int32 Variant) const;
 bool bEditingCode=false;
 /** Typing a username on the LAN tab (Enter starts and finishes). */
 bool bEditingName=false;
 /** Each player sends the username saved on their own machine; the server applies it. */
 UFUNCTION(Server,Reliable) void ServerSetPlayerName(const FString& Name);
 bool IsInMatch() const;
 /** LAN lobby: the match waits for the host; this screen lists players and teams. */
 bool IsInLobby() const;
 /** The local player on a listen server hosts the LAN match and starts it. */
 bool IsLobbyHost() const { return GetNetMode()==NM_ListenServer && IsLocalController(); }
 void ShowLobby();
 bool bLobbyScreen=false;
 /** Lobby rows: Start and Match settings (host only), Team (team modes), Weapon classes, Settings, Leave. */
 static constexpr int32 LobbyStartRow=0;
 static constexpr int32 LobbyTeamRow=1;
 static constexpr int32 LobbyClassRow=2;
 static constexpr int32 LobbySettingsRow=3;
 static constexpr int32 LobbyLeaveRow=4;
 /** Host only: the LAN setup (mode, map, bots, limits); applied on returning to the lobby. */
 static constexpr int32 LobbySetupRow=5;
 /** Host only, once someone has joined: Left / Right picks a joined player, Enter removes them for the session. */
 static constexpr int32 LobbyRemoveRow=6;
 /** Host: joined players (not the host) in lobby order, for the Remove player row. */
 TArray<APlayerController*> GetRemovablePlayers() const;
 int32 RemoveTarget=0;
 /** The host removed this player: keep the reason to show back in practice. */
 virtual void ClientWasKicked_Implementation(const FText& KickReason) override;
 UFUNCTION(Server,Reliable) void ServerRequestTeam(uint8 Team);
 UFUNCTION(Server,Reliable) void ServerStartLobbyMatch();
 /** Replays the last seconds before this player's death from the killer's eyes (local player only). */
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<class UCrosshairKillcam> Killcam;
 /** The killcam ended or was skipped (F): the host may respawn this player. */
 UFUNCTION(Server,Reliable) void ServerKillcamDone();
 /** A message from the host (kill confirmed / denied, team full); shown even without a pawn. */
 UFUNCTION(Client,Reliable) void ClientNotify(const FString& Text);
 FString Notice;
 double NoticeUntil=0;
 virtual void PlayerTick(float DeltaTime) override;
 bool bScoreboardHeld=false;
 void ShowHome();
 void StartPlaying();
 bool bHomeScreen=false,bFromHome=false;
 int32 EditingClass=0;
	int32 ControllerCalibrationStep = 0;
	int32 MenuSelection = 0;
	TArray<FString> GetMenuRows() const;
	TArray<int32> GetVisibleMenuRows() const;
	void SetMenuTab(int32 Tab);
	void ActivateMenuRow(int32 Row);
	void AdjustMenuRow(int32 Row, int32 Direction);
	int32 MenuTab = 0;
	static constexpr int32 MenuTabCount = 12;
	/** One-line explanation of a menu row, shown under the list. */
	FString GetRowHelp(int32 Row) const;
	/** Tabs whose practice tools are unavailable during a match. */
	bool IsTabLockedInMatch(int32 Tab) const { return IsInMatch() && (Tab==3 || Tab==4 || Tab==7); }
private:
	void ApplyGameplayInputMode();
	/** The menu belongs to the lobby and closes for everyone when the host starts. */
	bool bLobbyMenus = false;
	void CalibrateAxis(FKey Key, float Value);
	FVector2D CalibrationAxis = FVector2D::ZeroVector;
	FVector2D CalibrationDirection = FVector2D(1, 1);
	FVector2D PendingMouse = FVector2D::ZeroVector;
	FVector2D HeldStick = FVector2D::ZeroVector;
	void AdjustSelection(int32 Direction);
	void AdjustGraphics(int32 Offset,int32 Direction);
	void AdjustLan(int32 Offset,int32 Direction);
	void EditNameKey(const FKey& Key);
		void EditCodeKey(const FKey& Key);
	void ActivateSelection();
	int32 MapChoice = 0;
	UPROPERTY(Transient) mutable TObjectPtr<UCrosshairWeaponDefinition> GunsmithPreview;
	/** Shows a Gunsmith message (attachment limit) under the rows for a few seconds. */
	void GunsmithNotice(const FString& Text);
};

/** Small native prototype HUD: packaged-build feedback without debug drawing. */
UCLASS()
class PROJECT_CROSSHAIR_API ACrosshairHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
	virtual void NotifyHitBoxClick(FName BoxName) override;
private:
	void DrawMatch(class ACrosshairMatchState* Match, float Scale);
	void DrawMenu(ACrosshairPlayerController* PC, class ACrosshairMatchState* Match);
};
