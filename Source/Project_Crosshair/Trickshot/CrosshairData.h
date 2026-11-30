#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/SaveGame.h"
#include "CrosshairBotMatch.h"
#include "CrosshairData.generated.h"

class UInputAction;
class UInputMappingContext;
class USkeletalMesh;
class UStaticMesh;
class USoundBase;
class UMaterialInterface;

/** Cosmetic-only material overrides; an empty list keeps the authored mesh materials. */
USTRUCT(BlueprintType)
struct FCrosshairWeaponSkin
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UMaterialInterface>> Materials;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FLinearColor StockColor = FLinearColor(.055f,.075f,.045f);
};

UENUM(BlueprintType)
enum class ECrosshairLethalType : uint8 { Frag, Tomahawk };

/** A weapon's editable design, separate from the changing state of an equipped weapon. */
UENUM(BlueprintType)
enum class ECrosshairAimStyle : uint8 { IronSights, Scope, RedDot };

/** The six Gunsmith attachment slots. Option 0 in every slot is the weapon as it comes. */
UENUM(BlueprintType)
enum class ECrosshairAttachmentSlot : uint8 { Optic, Muzzle, Barrel, Magazine, Underbarrel, Stock, Count UMETA(Hidden) };

/** One weapon's attachment choices: an option index per ECrosshairAttachmentSlot (see CrosshairAttachmentRules). */
USTRUCT(BlueprintType)
struct FCrosshairAttachments
{
	GENERATED_BODY()
	UPROPERTY() uint8 Optic = 0;
	UPROPERTY() uint8 Muzzle = 0;
	UPROPERTY() uint8 Barrel = 0;
	UPROPERTY() uint8 Magazine = 0;
	UPROPERTY() uint8 Underbarrel = 0;
	UPROPERTY() uint8 Stock = 0;
	uint8 Get(ECrosshairAttachmentSlot Slot) const
	{
		const uint8 Values[] = {Optic, Muzzle, Barrel, Magazine, Underbarrel, Stock};
		return Slot < ECrosshairAttachmentSlot::Count ? Values[uint8(Slot)] : 0;
	}
	void Set(ECrosshairAttachmentSlot Slot, uint8 Value)
	{
		uint8* Values[] = {&Optic, &Muzzle, &Barrel, &Magazine, &Underbarrel, &Stock};
		if (Slot < ECrosshairAttachmentSlot::Count) *Values[uint8(Slot)] = Value;
	}
	bool operator==(const FCrosshairAttachments& O) const
	{ return Optic==O.Optic && Muzzle==O.Muzzle && Barrel==O.Barrel && Magazine==O.Magazine && Underbarrel==O.Underbarrel && Stock==O.Stock; }
	bool operator!=(const FCrosshairAttachments& O) const { return !(*this == O); }
};

UCLASS(BlueprintType)
class PROJECT_CROSSHAIR_API UCrosshairWeaponDefinition : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
	/** Weapon type, in DefaultLoadout order: 0 sniper, 1 assault rifle, 2 SMG, 3 pistol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="3")) int32 Category = 0;
	/** Walk and sprint speed while this weapon is in hand (1 = the soldier's normal speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Handling", meta=(ClampMin="0.5", ClampMax="1.5")) float MoveSpeedMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aiming") ECrosshairAimStyle AimStyle = ECrosshairAimStyle::IronSights;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin="0")) float BodyDamage = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Damage", meta=(ClampMin="0")) float HeadDamage = 100.f;
	/**
	 * Match damage against soldiers (players and bots, every match mode); practice targets use Body/HeadDamage.
	 * Black Ops style: full damage out to FalloffStart, easing to MinDamage at FalloffEnd (players have 100 health).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match damage", meta=(ClampMin="0")) float MatchMaxDamage = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match damage", meta=(ClampMin="0")) float MatchMinDamage = 100.f;
	/** Distances in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match damage", meta=(ClampMin="0")) float MatchFalloffStart = 100000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match damage", meta=(ClampMin="0")) float MatchFalloffEnd = 100000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match damage", meta=(ClampMin="0")) float MatchHeadMultiplier = 1.f;
	/** Arms and legs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Match damage", meta=(ClampMin="0")) float MatchLimbMultiplier = 1.f;
	/** Thin-wall penetration measures each solid's entry-to-exit distance in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Penetration", meta=(ClampMin="0")) float PenetrationDepth = 40.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Penetration", meta=(ClampMin="0", ClampMax="4")) int32 PenetrationLayers = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Penetration", meta=(ClampMin="0", ClampMax="1")) float PenetrationDamageScale = .75f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) bool bAutomatic = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1")) int32 MagazineSize = 5;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.03")) float ShotInterval = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1")) float ReloadSeconds = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float EquipSeconds = 0.25f;
 UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Animation",meta=(ClampMin="0.05",ClampMax="1")) float StowSeconds=.18f;
 UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Animation",meta=(ClampMin="0.05",ClampMax="1")) float DrawSeconds=.22f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="100")) float Range = 50000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float HipSpreadDegrees = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0")) float AimSpreadDegrees = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) float RecoilDegrees = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="10", ClampMax="110")) float AimFOV = 35.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01")) float AimSeconds = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USkeletalMesh> Mesh;
	/** Optional rigid model, in camera axes (X forward, Z up), with the grip at the origin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance") TObjectPtr<UStaticMesh> PresentationMesh;
	/** Left-hand grip on the presentation model (model space). Zero places it under the middle of the forward half. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance") FVector LeftHandGrip = FVector::ZeroVector;
	/** Disable when an authored model includes its own sights, scope and stock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance") bool bUsePrototypeGeometry = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance") TArray<FCrosshairWeaponSkin> Skins;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> FireSound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector HipOffset = FVector(45, 16, -16);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FVector AimOffset = FVector(45, 0, -9);
	UPROPERTY(EditAnywhere, BlueprintReadOnly) FRotator MeshRotation = FRotator(0, -90, 0);
	/** Gunsmith mount points on the presentation model (model space, cm, X forward, Z up). Top of the rail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") FVector OpticMount = FVector(3, 0, 10.9f);
	/** Front of the muzzle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") FVector MuzzleMount = FVector(49.3f, 0, 8);
	/** Underside of the fore-end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") FVector UnderbarrelMount = FVector(26, 0, 5);
	/** Where the magazine meets the gun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") FVector MagazineMount = FVector(12, 0, 0);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") float MagazineScale = 1.f;
	/** Butt of the stock. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") FVector StockMount = FVector(-28, 0, 3);
	/** Height of the iron sight line above the grip (model Z). Aiming centres the sight line on the screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attachments") float IronSightHeight = 12.8f;
	/** Set on the in-game copy of a weapon (CrosshairAttachmentRules::Apply). */
	UPROPERTY(Transient, BlueprintReadOnly) bool bSuppressed = false;
	UPROPERTY(Transient) FCrosshairAttachments AppliedAttachments;
	/** The authored weapon this in-game copy was made from. */
	UPROPERTY(Transient) TObjectPtr<UCrosshairWeaponDefinition> SourceDefinition;
};

/** Assets that connect physical buttons to gameplay intentions. */
UCLASS(BlueprintType)
class PROJECT_CROSSHAIR_API UCrosshairInputConfig : public UDataAsset
{
	GENERATED_BODY()
public:
/** Required actions are checked before any bindings are installed. */
	bool IsComplete() const
	{
		return Mapping && Move && MouseLook && StickLook && Jump && Sprint && Crouch && Fire && Aim && Reload && SwitchWeapon && Placement && RotateTarget && RemoveTarget && ClearTargets && SaveStart && Reset;
	}
	UPROPERTY(EditAnywhere) TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Move;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> MouseLook;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> StickLook;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Jump;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Sprint;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Crouch;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Fire;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Aim;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Reload;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> SwitchWeapon;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Placement;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> RotateTarget;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> RemoveTarget;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> ClearTargets;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> SaveStart;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Reset;
	UPROPERTY(EditAnywhere) TObjectPtr<UInputAction> Menu;
};

USTRUCT(BlueprintType)
struct FCrosshairClass
{
 GENERATED_BODY()
 UPROPERTY(EditAnywhere,BlueprintReadWrite) FString Name=TEXT("Custom class");
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Primary=0;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Secondary=1;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) ECrosshairLethalType Lethal=ECrosshairLethalType::Frag;
 /** Which model of the primary / secondary weapon type: 0 the first (e.g. Intervention), 1 the second (e.g. DSR-50). */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 PrimaryVariant=0;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 SecondaryVariant=0;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) FCrosshairAttachments PrimaryAttachments;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) FCrosshairAttachments SecondaryAttachments;
};

/**
 * Individual graphics options under a preset (CrosshairGraphics). Choosing a preset fills these in;
 * changing any of them afterwards shows the preset as "Custom". Quality levels are 0 Low .. 3 Epic.
 */
USTRUCT(BlueprintType)
struct FCrosshairGraphicsOptions
{
 GENERATED_BODY()
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 ViewDistance=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Shadows=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 GlobalIllumination=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Reflections=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Textures=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Effects=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 PostProcess=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Foliage=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Shading=3;
 /** 0 off, 1 FXAA, 2 TAA, 3 TSR (temporal super resolution). */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 AntiAliasing=3;
 /** Frames per second cap; 0 is unlimited. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 FrameRateLimit=0;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) bool bVSync=false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) bool bVolumetricFog=true;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) bool bVolumetricClouds=true;
 /** 0 off, 1 low, 2 high. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 MotionBlur=1;
 /** Film grain, vignette and a faint lens flare. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) bool bFilmEffects=true;
 /** Exposure offset in tenths of a stop, -5..+5. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Brightness=0;
 /** Image sharpening: 0 off, 1 low, 2 medium, 3 high. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 Sharpening=1;
 bool operator==(const FCrosshairGraphicsOptions& O) const
 {
  return ViewDistance==O.ViewDistance && Shadows==O.Shadows && GlobalIllumination==O.GlobalIllumination && Reflections==O.Reflections && Textures==O.Textures
   && Effects==O.Effects && PostProcess==O.PostProcess && Foliage==O.Foliage && Shading==O.Shading && AntiAliasing==O.AntiAliasing && FrameRateLimit==O.FrameRateLimit
   && bVSync==O.bVSync && bVolumetricFog==O.bVolumetricFog && bVolumetricClouds==O.bVolumetricClouds && MotionBlur==O.MotionBlur && bFilmEffects==O.bFilmEffects
   && Brightness==O.Brightness && Sharpening==O.Sharpening;
 }
};

USTRUCT(BlueprintType)
struct FCrosshairSettings
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float StickYawSpeed = 720.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float StickPitchSpeed = 540.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float StickDeadZone = 0.12f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float StickExponent = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MouseSensitivity = 0.12f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float AimSensitivity = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float FieldOfView = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bContinuousPractice = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bInvertControllerHorizontal = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bInvertControllerVertical = false;
	/** Hardware axis direction learned by the explicit Controls calibration. */
	UPROPERTY() FVector2D ControllerAxisDirection = FVector2D(1, 1);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TMap<FName, FName> WeaponSkins;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) ECrosshairLethalType LethalType = ECrosshairLethalType::Frag;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) TArray<FCrosshairClass> Classes;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 ActiveClass=0;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) bool bSandboxTargets=false;
 UPROPERTY() int32 ControlPresetVersion=0;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) FCrosshairBotMatchOptions BotMatch;
 /** Username for matches (offline and LAN) and the LAN host setup. */
 UPROPERTY(EditAnywhere,BlueprintReadWrite) FString PlayerName;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) FCrosshairLanOptions Lan;
 /** Graphics (CrosshairGraphics): applied only once the player has chosen, so a fresh install keeps engine defaults. */
 UPROPERTY() bool bGraphicsConfigured=false;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 GraphicsPreset=3;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) int32 ResolutionScale=100;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) bool bRayTracing=true;
 UPROPERTY(EditAnywhere,BlueprintReadWrite) FCrosshairGraphicsOptions GraphicsOptions;
 /** 1 once GraphicsOptions exist in the save; older configured saves get their preset's options on load. */
 UPROPERTY() int32 GraphicsVersion=0;
};

USTRUCT(BlueprintType)
struct FCrosshairReplayEntry
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) FString Name;
	UPROPERTY(BlueprintReadOnly) FString Map;
	UPROPERTY(BlueprintReadOnly) FString RecordedAt;
 UPROPERTY() FString ImportedMapId;
	UPROPERTY(BlueprintReadOnly) float HitSeconds = 0.f;
	/** Match kill description; empty for practice hits. */
	UPROPERTY(BlueprintReadOnly) FString Label;
	UPROPERTY(BlueprintReadOnly) int32 FormatVersion = 1;
};

UCLASS()
class PROJECT_CROSSHAIR_API UCrosshairSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() FCrosshairSettings Settings;
	UPROPERTY() TArray<FCrosshairReplayEntry> Replays;
};

/** Which guns a class may carry, by index in the character's DefaultLoadout (Sniper, AR, SMG, Pistol). */
namespace CrosshairLoadoutRules
{
	constexpr int32 Sniper = 0, AR = 1, SMG = 2, Pistol = 3;
	inline bool IsPrimary(int32 Index) { return Index == Sniper || Index == AR || Index == SMG; }
	inline bool IsSecondary(int32 Index) { return Index == SMG || Index == Pistol; }
	/** Makes any pair legal. A secondary that is not allowed, or duplicates the primary, becomes the SMG or the pistol. */
	inline void Sanitize(int32& Primary, int32& Secondary)
	{
		if (!IsPrimary(Primary)) Primary = Sniper;
		if (!IsSecondary(Secondary)) Secondary = Primary == SMG ? Pistol : SMG;
		if (Secondary == Primary) Secondary = Pistol;
	}
	/** Next primary in the menu; the secondary moves to the pistol if the SMG was just taken as primary. */
	inline void StepPrimary(int32& Primary, int32& Secondary, int32 Direction)
	{
		Primary = (Primary + Direction + 3) % 3;
		if (Secondary == Primary) Secondary = Pistol;
	}
	/** Swaps between SMG and pistol; an SMG primary leaves only the pistol. */
	inline void StepSecondary(int32 Primary, int32& Secondary)
	{
		const int32 Other = Secondary == SMG ? Pistol : SMG;
		if (Other != Primary) Secondary = Other;
	}
	/**
	 * Every weapon type has several models (variants). The menu steps through each model of each allowed type in turn:
	 * Intervention, DSR-50, M4A1, AK-47 and so on. VariantCounts holds the number of models per type (index = type).
	 */
	inline int32 VariantCount(TConstArrayView<int32> VariantCounts, int32 Type) { return VariantCounts.IsValidIndex(Type) ? FMath::Max(1, VariantCounts[Type]) : 1; }
	inline void StepModel(int32& Type, int32& Variant, int32 Direction, TConstArrayView<int32> AllowedTypes, TConstArrayView<int32> VariantCounts)
	{
		TArray<TPair<int32, int32>> Models;
		for (int32 Allowed : AllowedTypes)
			for (int32 v = 0; v < VariantCount(VariantCounts, Allowed); ++v) Models.Add({Allowed, v});
		if (Models.IsEmpty()) return;
		int32 Index = Models.IndexOfByPredicate([&](const TPair<int32, int32>& M) { return M.Key == Type && M.Value == Variant; });
		Index = Index == INDEX_NONE ? 0 : (Index + Direction % Models.Num() + Models.Num()) % Models.Num();
		Type = Models[Index].Key; Variant = Models[Index].Value;
	}
	/** Next primary model; the secondary moves to the first pistol if the SMG type was just taken as primary. */
	inline void StepPrimaryModel(int32& Primary, int32& PrimaryVariant, int32& Secondary, int32& SecondaryVariant, int32 Direction, TConstArrayView<int32> VariantCounts)
	{
		StepModel(Primary, PrimaryVariant, Direction, {Sniper, AR, SMG}, VariantCounts);
		if (Secondary == Primary) { Secondary = Pistol; SecondaryVariant = 0; }
	}
	/** Next secondary model: every SMG model (unless the primary is an SMG) and every pistol model. */
	inline void StepSecondaryModel(int32 Primary, int32& Secondary, int32& SecondaryVariant, int32 Direction, TConstArrayView<int32> VariantCounts)
	{
		if (Primary == SMG) StepModel(Secondary, SecondaryVariant, Direction, {Pistol}, VariantCounts);
		else StepModel(Secondary, SecondaryVariant, Direction, {SMG, Pistol}, VariantCounts);
	}
	/** How long after possessing a soldier the host still accepts the joined player's class (it arrives one round trip later). */
	constexpr float SpawnLoadoutSeconds = 5.f;
	/**
	 * Host check for a joined player's class request. Applying a class refills ammo and lethals, so the host takes it
	 * once per life, while alive and just after spawning. A class picked later waits for the next spawn.
	 */
	inline bool AcceptsMatchLoadout(bool bInMatch, int32 WeaponCount, bool bDead, bool bAlreadyApplied, float SecondsSincePossessed)
	{
		return bInMatch && WeaponCount >= 2 && !bDead && !bAlreadyApplied && SecondsSincePossessed >= 0.f && SecondsSincePossessed <= SpawnLoadoutSeconds;
	}
}

/**
 * Gunsmith rules. Each weapon has six attachment slots (Optic, Muzzle, Barrel, Magazine, Underbarrel, Stock), but at
 * most MaxChanged of them may differ from the weapon as it comes. Option 0 is always that standard part.
 */
namespace CrosshairAttachmentRules
{
	constexpr int32 SlotCount = int32(ECrosshairAttachmentSlot::Count);
	constexpr int32 MaxChanged = SlotCount / 2;
	/** Optic options. Factory is the weapon's own sight: the scope on a sniper, iron sights on everything else. */
	enum EOptic : uint8 { FactoryOptic = 0, IronSights = 1, RedDotSight = 2, FullScope = 3 };
	/** Sight-line height above an optic's mount (cm); aiming centres it on the screen. */
	constexpr float ScopeSightHeight = 4.5f, RedDotSightHeight = 3.4f;
	/** Extra muzzle length added by the long barrel (cm); muzzle attachments sit beyond it. */
	constexpr float LongBarrelLength = 8.f;
	/** What a weapon accepts: pistols take no full scope, foregrip or stock; only scoped weapons can swap to iron sights. */
	struct FKind { bool bSidearm = false; bool bScoped = false; };
	inline FKind KindOf(const UCrosshairWeaponDefinition& W) { return {W.Category == CrosshairLoadoutRules::Pistol, W.AimStyle == ECrosshairAimStyle::Scope}; }
	inline int32 OptionCount(ECrosshairAttachmentSlot Slot) { return Slot == ECrosshairAttachmentSlot::Optic ? 4 : 3; }
	inline bool IsAllowed(ECrosshairAttachmentSlot Slot, int32 Option, FKind K)
	{
		if (Option == 0) return Slot < ECrosshairAttachmentSlot::Count;
		if (Option < 0 || Option >= OptionCount(Slot)) return false;
		switch (Slot)
		{
		case ECrosshairAttachmentSlot::Optic: return Option == IronSights ? K.bScoped : Option == RedDotSight ? true : !K.bScoped && !K.bSidearm;
		case ECrosshairAttachmentSlot::Underbarrel: return Option == 2 || !K.bSidearm;
		case ECrosshairAttachmentSlot::Stock: return !K.bSidearm;
		default: return true;
		}
	}
	inline int32 CountChanged(const FCrosshairAttachments& A)
	{
		int32 Count = 0;
		for (int32 i = 0; i < SlotCount; ++i) Count += A.Get(ECrosshairAttachmentSlot(i)) != 0;
		return Count;
	}
	/** Makes any choice legal for this weapon: parts it cannot take become standard, and only the first MaxChanged changes are kept. */
	inline void Sanitize(FCrosshairAttachments& A, FKind K)
	{
		int32 Changed = 0;
		for (int32 i = 0; i < SlotCount; ++i)
		{
			const ECrosshairAttachmentSlot Slot = ECrosshairAttachmentSlot(i);
			if (!IsAllowed(Slot, A.Get(Slot), K) || (A.Get(Slot) != 0 && Changed >= MaxChanged)) A.Set(Slot, 0);
			Changed += A.Get(Slot) != 0;
		}
	}
	enum class EStepResult : uint8 { Changed, AtLimit, NoOptions };
	/** Next allowed option in a slot (Left / Right in the Gunsmith). A standard slot cannot change once MaxChanged slots are in use. */
	inline EStepResult Step(FCrosshairAttachments& A, ECrosshairAttachmentSlot Slot, int32 Direction, FKind K)
	{
		const int32 Current = A.Get(Slot), Count = OptionCount(Slot);
		const bool bAtLimit = Current == 0 && CountChanged(A) >= MaxChanged;
		bool bAnyOption = false;
		for (int32 i = 1; i < Count; ++i)
		{
			const int32 Candidate = ((Current + (Direction < 0 ? -i : i)) % Count + Count) % Count;
			if (!IsAllowed(Slot, Candidate, K) || Candidate == Current) continue;
			bAnyOption = true;
			if (bAtLimit && Candidate != 0) continue;
			A.Set(Slot, uint8(Candidate));
			return EStepResult::Changed;
		}
		return bAnyOption ? EStepResult::AtLimit : EStepResult::NoOptions;
	}
	inline FString SlotName(ECrosshairAttachmentSlot Slot)
	{
		static const TCHAR* Names[] = {TEXT("Optic"), TEXT("Muzzle"), TEXT("Barrel"), TEXT("Magazine"), TEXT("Underbarrel"), TEXT("Stock")};
		return Slot < ECrosshairAttachmentSlot::Count ? Names[uint8(Slot)] : TEXT("");
	}
	inline FString OptionName(ECrosshairAttachmentSlot Slot, int32 Option, FKind K)
	{
		switch (Slot)
		{
		case ECrosshairAttachmentSlot::Optic:
		{
			static const TCHAR* Names[] = {TEXT(""), TEXT("Iron sights"), TEXT("Red dot"), TEXT("Full scope")};
			return Option == 0 ? FString(K.bScoped ? TEXT("Sniper scope") : TEXT("Iron sights")) : FString(Names[FMath::Clamp(Option, 0, 3)]);
		}
		case ECrosshairAttachmentSlot::Muzzle: { static const TCHAR* Names[] = {TEXT("None"), TEXT("Suppressor"), TEXT("Muzzle brake")}; return Names[FMath::Clamp(Option, 0, 2)]; }
		case ECrosshairAttachmentSlot::Barrel: { static const TCHAR* Names[] = {TEXT("Standard"), TEXT("Long barrel"), TEXT("Short barrel")}; return Names[FMath::Clamp(Option, 0, 2)]; }
		case ECrosshairAttachmentSlot::Magazine: { static const TCHAR* Names[] = {TEXT("Standard"), TEXT("Extended mag"), TEXT("Dual mags")}; return Names[FMath::Clamp(Option, 0, 2)]; }
		case ECrosshairAttachmentSlot::Underbarrel: { static const TCHAR* Names[] = {TEXT("None"), TEXT("Foregrip"), TEXT("Laser sight")}; return Names[FMath::Clamp(Option, 0, 2)]; }
		case ECrosshairAttachmentSlot::Stock: { static const TCHAR* Names[] = {TEXT("Standard"), TEXT("Light stock"), TEXT("Heavy stock")}; return Names[FMath::Clamp(Option, 0, 2)]; }
		default: return FString();
		}
	}
	/** One line on what an option does, for the Gunsmith help line. */
	inline FString OptionEffect(ECrosshairAttachmentSlot Slot, int32 Option)
	{
		if (Option == 0) return TEXT("The weapon's standard part. Does not count towards the attachment limit.");
		switch (Slot)
		{
		case ECrosshairAttachmentSlot::Optic: return Option == IronSights ? TEXT("Open sights: faster aiming and a wider view, no scope overlay.")
			: Option == RedDotSight ? TEXT("Reflex sight with a red dot: clear view and a slight zoom.") : TEXT("Full sniper scope: high zoom and a scope overlay. Slower aiming.");
		case ECrosshairAttachmentSlot::Muzzle: return Option == 1 ? TEXT("Quieter shots and 10% less recoil. Shorter damage range.") : TEXT("25% less recoil. Slightly wider hip fire.");
		case ECrosshairAttachmentSlot::Barrel: return Option == 1 ? TEXT("30% longer damage range and deeper wallbangs. Slower aiming and movement.") : TEXT("Tighter hip fire and faster aiming. Shorter damage range.");
		case ECrosshairAttachmentSlot::Magazine: return Option == 1 ? TEXT("50% more rounds per magazine. Slower reloads.") : TEXT("Two magazines taped together: 35% faster reloads.");
		case ECrosshairAttachmentSlot::Underbarrel: return Option == 1 ? TEXT("30% less recoil and steadier aim.") : TEXT("40% tighter hip fire.");
		case ECrosshairAttachmentSlot::Stock: return Option == 1 ? TEXT("Faster movement and aiming. More recoil.") : TEXT("20% less recoil and steadier aim. Slower movement and aiming.");
		default: return FString();
		}
	}
	/**
	 * Turns a copy of a weapon's design into the weapon with these attachments. Every machine runs this on the same
	 * replicated choices, so hosts and clients agree on magazine size, spread, recoil and movement speed.
	 */
	inline void Apply(UCrosshairWeaponDefinition& W, const FCrosshairAttachments& A, FKind K)
	{
		W.AppliedAttachments = A;
		W.bSuppressed = false;
		auto ScaleRange = [&W](float Scale) { W.MatchFalloffStart *= Scale; W.MatchFalloffEnd *= Scale; };
		switch (A.Optic)
		{
		case IronSights:
			if (K.bScoped) { W.AimStyle = ECrosshairAimStyle::IronSights; W.AimFOV = FMath::Max(W.AimFOV, 55.f); W.AimSeconds *= .8f; W.AimOffset.Z = -W.IronSightHeight; }
			break;
		case RedDotSight:
			W.AimStyle = ECrosshairAimStyle::RedDot;
			W.AimFOV = K.bScoped ? FMath::Max(W.AimFOV, 50.f) : FMath::Max(20.f, W.AimFOV - 5.f);
			if (K.bScoped) W.AimSeconds *= .85f;
			W.AimOffset.Z = -(W.OpticMount.Z + RedDotSightHeight);
			break;
		case FullScope:
			if (!K.bScoped && !K.bSidearm) { W.AimStyle = ECrosshairAimStyle::Scope; W.AimFOV = FMath::Min(W.AimFOV, 30.f); W.AimSeconds += .08f; W.AimOffset.Z = -(W.OpticMount.Z + ScopeSightHeight); }
			break;
		default: break;
		}
		if (A.Muzzle == 1) { W.bSuppressed = true; W.RecoilDegrees *= .9f; ScaleRange(.8f); W.PenetrationDepth *= .85f; }
		else if (A.Muzzle == 2) { W.RecoilDegrees *= .75f; W.HipSpreadDegrees *= 1.1f; }
		if (A.Barrel == 1) { ScaleRange(1.3f); W.PenetrationDepth *= 1.25f; W.AimSeconds *= 1.1f; W.MoveSpeedMultiplier -= .02f; }
		else if (A.Barrel == 2) { W.HipSpreadDegrees *= .8f; W.AimSeconds *= .9f; ScaleRange(.85f); }
		if (A.Magazine == 1) { W.MagazineSize = FMath::Max(W.MagazineSize + 1, FMath::RoundToInt(W.MagazineSize * 1.5f)); W.ReloadSeconds *= 1.15f; }
		else if (A.Magazine == 2) W.ReloadSeconds *= .65f;
		if (A.Underbarrel == 1 && !K.bSidearm) { W.RecoilDegrees *= .7f; W.AimSpreadDegrees *= .8f; }
		else if (A.Underbarrel == 2) W.HipSpreadDegrees *= .6f;
		if (A.Stock == 1 && !K.bSidearm) { W.MoveSpeedMultiplier += .04f; W.AimSeconds *= .85f; W.RecoilDegrees *= 1.15f; }
		else if (A.Stock == 2 && !K.bSidearm) { W.RecoilDegrees *= .8f; W.AimSpreadDegrees *= .7f; W.AimSeconds *= 1.1f; W.MoveSpeedMultiplier -= .02f; }
		W.MoveSpeedMultiplier = FMath::Clamp(W.MoveSpeedMultiplier, .8f, 1.2f);
		W.AimSeconds = FMath::Max(.05f, W.AimSeconds);
		W.ReloadSeconds = FMath::Max(.1f, W.ReloadSeconds);
	}
}

namespace CrosshairRules
{
	enum class EHitZone : uint8 { Body, Head, Limb };
	/** Skeleton bone -> hit zone: the head bone is a headshot; arm and leg bones are limbs. */
	inline EHitZone ZoneForBone(FName Bone)
	{
		if (Bone == TEXT("head")) return EHitZone::Head;
		const FString Name = Bone.ToString();
		for (const TCHAR* Limb : {TEXT("upperarm"), TEXT("lowerarm"), TEXT("hand"), TEXT("thigh"), TEXT("calf"), TEXT("foot"), TEXT("ball")})
			if (Name.Contains(Limb)) return EHitZone::Limb;
		return EHitZone::Body;
	}
	/** One bullet's match damage at a distance (cm), before wallbang scaling. */
	inline float MatchDamage(const UCrosshairWeaponDefinition& W, float DistanceCm, EHitZone Zone)
	{
		const float Span = W.MatchFalloffEnd - W.MatchFalloffStart;
		const float Alpha = Span <= 0.f ? (DistanceCm > W.MatchFalloffStart ? 1.f : 0.f) : FMath::Clamp((DistanceCm - W.MatchFalloffStart) / Span, 0.f, 1.f);
		const float Base = FMath::Lerp(W.MatchMaxDamage, W.MatchMinDamage, Alpha);
		return Base * (Zone == EHitZone::Head ? W.MatchHeadMultiplier : Zone == EHitZone::Limb ? W.MatchLimbMultiplier : 1.f);
	}
	// Radial dead zone: preserve stick direction and rescale the remaining usable travel.
	inline FVector2D FilterStick(FVector2D Input, float DeadZone, float Exponent)
	{
		const float Length = Input.Size();
		DeadZone = FMath::Clamp(DeadZone, 0.f, 0.9f);
		if (Length <= DeadZone) return FVector2D::ZeroVector;
		return Input / Length * FMath::Pow(FMath::Clamp((Length - DeadZone) / (1.f - DeadZone), 0.f, 1.f), FMath::Max(0.1f, Exponent));
	}
	/** Stick rate integrates over time, so the same input turns equally at different frame rates. */
	inline FVector2D StickDelta(FVector2D Input, const FCrosshairSettings& Settings, float AimAlpha, float DeltaSeconds)
	{
		const FVector2D Axis = FilterStick(Input * Settings.ControllerAxisDirection, Settings.StickDeadZone, Settings.StickExponent);
		const float Scale = DeltaSeconds * FMath::Lerp(1.f, Settings.AimSensitivity, AimAlpha);
		return FVector2D(Axis.X * Settings.StickYawSpeed * (Settings.bInvertControllerHorizontal ? -1.f : 1.f),
			Axis.Y * Settings.StickPitchSpeed * (Settings.bInvertControllerVertical ? -1.f : 1.f)) * Scale;
	}
	/** Raw mouse displacement is already integrated; never multiply by frame time. */
	inline FVector2D MouseDelta(FVector2D Input, const FCrosshairSettings& Settings, float AimAlpha)
	{
		return Input * Settings.MouseSensitivity * FMath::Lerp(1.f, Settings.AimSensitivity, AimAlpha);
	}
	inline float RemainingHealth(float Health, float Damage)
	{
		const float Remaining = FMath::Max(0.f, Health - Damage);
		return Remaining <= .001f ? 0.f : Remaining;
	}
	inline bool CanFire(int32 Ammo, bool bReloading, double Now, double NextShot)
	{
		return Ammo > 0 && !bReloading && Now + UE_SMALL_NUMBER >= NextShot;
	}
}
