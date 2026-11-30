#pragma once
#include "CoreMinimal.h"
#include "Project_CrosshairCharacter.h"
#include "CrosshairData.h"
#include "CrosshairCharacter.generated.h"

class UCrosshairCombatAppearance;
class UCrosshairInventoryComponent;
class UCrosshairLethalComponent;
class UCrosshairTraversalComponent;
class UCrosshairStanceComponent;
class UCrosshairPlacementComponent;
class UCrosshairAttemptComponent;
class UCrosshairHealthComponent;
class UCrosshairSoldierAppearance;
class UCrosshairInputConfig;
class UCrosshairWeaponDefinition;
class UAnimSequence;
class UMaterialInterface;
class ACrosshairDummy;

USTRUCT()
struct FCrosshairViewState
{
	GENERATED_BODY()
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY() float FOV = 90;
	UPROPERTY() float AimAlpha = 0;
	UPROPERTY() int32 HitSequence = 0;
	UPROPERTY() bool bHeadshot = false;
	UPROPERTY() bool bWallbang = false;
};

UCLASS(Blueprintable)
class PROJECT_CROSSHAIR_API ACrosshairCharacter : public AProject_CrosshairCharacter
{
	GENERATED_BODY()
public:
	ACrosshairCharacter();
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanJumpWhileFalling() const override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(EEndPlayReason::Type Reason) override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairInventoryComponent> Inventory;
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UCrosshairCombatAppearance> CombatAppearance;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairLethalComponent> Lethals;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairTraversalComponent> Traversal;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairStanceComponent> Stance;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairPlacementComponent> Placement;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairAttemptComponent> Attempt;
	/** Match-only health; practice never damages players. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairHealthComponent> Health;
	/** Match soldier uniform on the world body (bots and other players). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCrosshairSoldierAppearance> MatchAppearance;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TObjectPtr<UCrosshairInputConfig> Inputs;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float WalkSpeed = 450;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float SprintSpeed = 680;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float CrouchSpeed = 220;
	/** Seconds to build from run speed to full sprint speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float SprintBuildSeconds = .25f;
	/** Largest angle (degrees) off the view direction that still counts as sprinting. Bots are exempt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float SprintMaxAngle = 60;
	/** Extra field of view at full sprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Movement") float SprintFOVKick = 6;
	/** Prototype tuning. Speeds use cm/s; jump and gravity remain in CharacterMovement. */
	UPROPERTY(EditDefaultsOnly, Category="Loadout") TArray<TObjectPtr<UCrosshairWeaponDefinition>> DefaultLoadout;
	/** Other models of each weapon type (each sets its Category): the DSR-50 beside the Intervention, and so on. */
	UPROPERTY(EditDefaultsOnly, Category="Loadout") TArray<TObjectPtr<UCrosshairWeaponDefinition>> WeaponVariants;
	UPROPERTY(EditDefaultsOnly, Category="Targets") TSubclassOf<ACrosshairDummy> TargetClass;
	UPROPERTY(EditDefaultsOnly, Category="Presentation") TObjectPtr<UAnimSequence> IdleAnimation;
	UPROPERTY(EditDefaultsOnly, Category="Presentation") TObjectPtr<UAnimSequence> BodyIdleAnimation;
	UPROPERTY(EditDefaultsOnly, Category="Presentation") TObjectPtr<UAnimSequence> ReloadAnimation;
	/** Arms-only masks preserve the mannequin materials without showing its torso. */
	UPROPERTY(EditDefaultsOnly, Category="Presentation") TArray<TObjectPtr<UMaterialInterface>> FirstPersonArmMaterials;
	UFUNCTION(BlueprintPure) bool CanAct() const;
	bool IsReplayPlayback() const;
	float GetAimAlpha() const { return AimAlpha; }
	/** How far aimed down sights this soldier is on any machine (other players' soldiers use the host's value). */
	float GetSharedAimAlpha() const { return HasAuthority() || IsLocallyControlled() ? AimAlpha : SharedAim / 255.f; }
	void ApplyRecoil(float Degrees);
	void TargetHit(ACrosshairDummy* Target, bool bHeadshot = false, bool bWallbang = false);
	void StopActions();
	virtual void PossessedBy(AController* NewController) override;
	/** Local player at each spawn: adds this soldier's controls; a LAN client also sends its saved class to the host. */
	virtual void PawnClientRestart() override;
	bool IsBot() const;
	bool IsInMatch() const;
	/** Bots and remote players present a third-person soldier carrying the weapon. */
	bool UsesWorldPresentation() const;
	void HandleDeath();
	/** Local player's match kill: labels it (tricks, weapon, distance) and saves it to Replays. */
	void RecordMatchKill(const ACrosshairCharacter* Victim, bool bHeadshot, bool bWallbang, const FString& Weapon, bool bScopedWeapon, bool bLethal);
	/** Absolute yaw turned within the last Window seconds (spin detection for 360s). */
	float GetRecentSpin(double Window = 1.5) const;
	/** Marks the recording player so replay playback follows them rather than a bot. */
	UPROPERTY(Replicated) bool bReplayFocus = false;
	FString TrickshotBanner;
	float TrickshotUntil = 0;
	void SetBotInput(bool bAim, bool bSprint) { bAimHeld = bAim; bSprintHeld = bSprint; }
	bool IsAimHeld() const { return bAimHeld; }
	/** Sprint intent; on the host this is what a joined player last reported. */
	bool WantsSprint() const { return bSprintHeld; }
	/** True while actually sprinting: the only state that can start a slide or a dive. */
	bool IsSprinting() const;
	/** 0 to 1 sprint build-up, for the speed, view and weapon. */
	float GetSprintAlpha() const { return SprintAlpha; }
	/** 0 to 1 eased weights for the first-person weapon during a slide and a dive. */
	float GetSlideView() const { return SlideView; }
	float GetDiveView() const { return DiveView; }
	/** Tests: shows this soldier's third-person body and carried weapon even to its own player. */
	bool bForceWorldBody = false;
	/** Left Ctrl / right stick click: lie down, get up, or dive while sprinting. */
	void PronePressed();
	/** LAN client -> host: sprint and aim change movement speed, so the host must simulate the same intent. */
	UFUNCTION(Server, Reliable) void ServerSetMoveIntent(bool bSprint, bool bAim);
	/** LAN client -> host: weapons and lethals run on the host, which decides hits and damage. */
	UFUNCTION(Server, Reliable) void ServerFire(bool bPressed, FRotator AimRotation);
	UFUNCTION(Server, Reliable) void ServerReload();
	UFUNCTION(Server, Reliable) void ServerSelectWeaponSlot(int32 Slot);
	/** 0 = prepare (hold), 1 = throw (release), 2 = change lethal. */
	UFUNCTION(Server, Reliable) void ServerLethal(uint8 Action);
	/** The joined player's own saved class, applied on the host at each spawn. */
	UFUNCTION(Server, Reliable) void ServerApplyLoadout(const FCrosshairClass& Class);
	/** Walk and sprint speed scale from the weapon in hand (its model and attachments); 1 without one. */
	float GetWeaponMoveSpeedMultiplier() const;
	/** Host -> LAN client: hit markers and kill labels for that player's own shots. */
	UFUNCTION(Client, Unreliable) void ClientTargetHit(bool bHeadshot, bool bWallbang);
	UFUNCTION(Client, Reliable) void ClientMatchKill(const ACrosshairCharacter* Victim, bool bHeadshot, bool bWallbang, const FString& Weapon, bool bScopedWeapon, bool bLethal);
	/** True for a pawn the host simulates for a joined LAN player. */
	bool IsRemotePlayer() const { return HasAuthority() && !IsLocallyControlled() && !IsBot(); }
 void SelectWeaponSlot(int32 Slot);
 void ControllerSprintPressed();
	void ApplyLookInput(FVector2D MouseDelta, FVector2D StickAxis, float DeltaSeconds);
	void Notify(const FString& Text);
	FString Notice;
	float NoticeUntil = 0;
	float HitMarkerUntil = 0;
	bool bLastHitHeadshot = false;
	bool bLastHitWallbang = false;
private:
	void Move(const FInputActionValue& Value);
	void JumpPressed();
	void JumpReleased();
	void SprintPressed();
	void SprintReleased();
	void CrouchPressed();
	void FirePressed();
	void FireReleased();
	void AimPressed();
	void AimReleased();
	void ReloadPressed();
	void SwitchPressed();
	void PlacementPressed();
	void RotatePressed();
	void RemovePressed();
	void ClearPressed();
	void SavePressed();
	void ResetPressed();
	void MenuPressed();
	UPROPERTY(Replicated) FCrosshairViewState RecordedView;
	/** Aim-down-sights amount (0-255) for the killcam on other machines; the owner has its own. */
	UPROPERTY(Replicated) uint8 SharedAim = 0;
	bool bAimHeld = false;
	bool bSprintHeld = false;
 bool bControllerSprint=false;
	bool bArmsReloading = false;
	FTransform ArmsFromGrip = FTransform::Identity;
	FDelegateHandle ArmsPoseHandle;
	void UpdateArmsPresentation();
	void ConfigureMatchBody();
	bool bMatchBodyConfigured = false;
	TArray<TPair<double, float>> YawHistory;
	float LastYaw = 0;
	bool bHasLastYaw = false;
	bool bSentSprint = false, bSentAim = false;
	/** Host only: a joined player's class was already applied to this soldier, and when it was possessed. */
	bool bMatchLoadoutApplied = false;
	double PossessedAt = -100;
	float AimAlpha = 0;
	float SprintAlpha = 0;
	float SlideView = 0, DiveView = 0;
	float EyeHeight = 64;
	bool WantsToSprint(bool bWantsAim) const;
	int32 PresentedHit = 0;
};
