#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "CrosshairData.h"
#include "CrosshairWeapon.generated.h"

class UCrosshairWeaponDefinition;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class ACrosshairCharacter;
class UStaticMesh;

/** Visible Gunsmith parts. Each has a generated model in /Game/Crosshair/Weapons/Attachments. */
enum class ECrosshairWeaponPart : uint8 { Scope, RedDot, Suppressor, MuzzleBrake, LongBarrel, ExtendedMag, DualMag, Foregrip, Laser, LightStock, HeavyStock, Count };

/** A part to show and where it goes on the presentation model (model space). */
struct FCrosshairPartPlacement
{
	ECrosshairWeaponPart Part = ECrosshairWeaponPart::Count;
	FVector Location = FVector::ZeroVector;
	float Scale = 1.f;
};

/**
 * The weapon models of each type and the Gunsmith parts. Models come from the soldier's DefaultLoadout (first model of
 * each type) and WeaponVariants (the others); without a soldier, from the practice soldier Blueprint's defaults.
 */
namespace CrosshairWeaponCatalog
{
	PROJECT_CROSSHAIR_API UCrosshairWeaponDefinition* Find(const UObject* Context, int32 Type, int32 Variant);
	PROJECT_CROSSHAIR_API int32 VariantCount(const UObject* Context, int32 Type);
	/** Number of models of each of the four types, for CrosshairLoadoutRules::StepPrimaryModel. */
	PROJECT_CROSSHAIR_API TArray<int32> VariantCounts(const UObject* Context);
	PROJECT_CROSSHAIR_API UStaticMesh* PartMesh(ECrosshairWeaponPart Part);
	/** The parts a weapon with these attachments shows, placed on its model. */
	PROJECT_CROSSHAIR_API TArray<FCrosshairPartPlacement> Placements(const UCrosshairWeaponDefinition& Weapon);
	/**
	 * The weapon Base becomes with these attachments: one shared, read-only copy per combination, kept for the session.
	 * Kept because killcam history and other soldiers hold plain pointers to it; there are only a few dozen in practice.
	 */
	PROJECT_CROSSHAIR_API UCrosshairWeaponDefinition* Build(UCrosshairWeaponDefinition* Base, const FCrosshairAttachments& Attachments);
}

UCLASS(Blueprintable)
class PROJECT_CROSSHAIR_API ACrosshairWeapon : public AActor
{
	GENERATED_BODY()
public:
	ACrosshairWeapon();
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void Initialize(UCrosshairWeaponDefinition* InDefinition);
	/** Host: equips this actor with a weapon model and its attachments (made legal for that weapon first). */
	void Configure(UCrosshairWeaponDefinition* InBase, const FCrosshairAttachments& InAttachments);
	/** The authored weapon this actor carries (asset); Definition is the in-game copy with attachments applied. */
	UPROPERTY(ReplicatedUsing=OnRep_Definition, BlueprintReadOnly) TObjectPtr<UCrosshairWeaponDefinition> BaseDefinition;
	UPROPERTY(ReplicatedUsing=OnRep_Definition, BlueprintReadOnly) FCrosshairAttachments Attachments;
	/** Gunsmith parts shown on the model, in ECrosshairWeaponPart order. */
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> AttachmentParts;
	void SetEquipped(bool bEquipped);
 void BeginStow();
 void BeginDraw(float Delay);
 bool IsSwitching() const;
 /** The host's clock. Draw, stow and reload start times are stamped on the host, and a LAN client's own clock started later. */
 float GetSharedTime() const;
 /** Shots fired so far (replicated); the killcam replays the killer's shots from it. */
 int32 GetShotSequence() const { return ShotSequence; }
 void UpdateCarry();
	void StartFire();
	void StopFire();
	void Reload();
	void ResetWeapon();
	void UpdatePresentation(float AimAlpha);
	UFUNCTION(BlueprintCallable) bool SetSkin(FName Id);
	void CycleSkin(int32 Direction);
	UFUNCTION(BlueprintPure) FText GetSkinName() const;
	UPROPERTY(ReplicatedUsing=OnRep_Skin, BlueprintReadOnly) FName SkinId;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USkeletalMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> PresentationMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Details;
	/** The weapon in play: BaseDefinition with Attachments applied, built on every machine from the replicated pair. */
	UPROPERTY(Transient, BlueprintReadOnly) TObjectPtr<UCrosshairWeaponDefinition> Definition;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Ammo = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) bool bReloading = false;
	UPROPERTY(Replicated, BlueprintReadOnly) bool bEquipped = false;
	UPROPERTY(Replicated) float ReloadStartedAt = 0;
 UPROPERTY(Replicated,BlueprintReadOnly) bool bStowing=false;
 UPROPERTY(Replicated,BlueprintReadOnly) bool bHolstered=false;
 UPROPERTY(Replicated) float StowStartedAt=-1000;
 UPROPERTY(Replicated) float DrawStartedAt=-1000;
protected:
	virtual void BeginPlay() override;
	UFUNCTION() void OnRep_Definition();
	UFUNCTION() void OnRep_Skin();
	UFUNCTION() void OnRep_Shot();
	void TryFire();
	/** Places the Gunsmith parts on the model and matches them to the model's visibility. */
	void UpdateAttachmentParts();
	UPROPERTY(ReplicatedUsing=OnRep_Shot) int32 ShotSequence = 0;
	UPROPERTY(Replicated) FVector_NetQuantize LastImpact;
	int32 PresentedShot = 0;
	bool bTriggerHeld = false;
	double NextShotAt = 0;
	double ReloadEndsAt = 0;
	float Kick = 0;
};

/** Owns the loadout. The Character only forwards input to this component. */
UCLASS(ClassGroup=(Crosshair), meta=(BlueprintSpawnableComponent))
class PROJECT_CROSSHAIR_API UCrosshairInventoryComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UCrosshairInventoryComponent();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	UFUNCTION(BlueprintPure) ACrosshairWeapon* GetCurrent() const;
 ACrosshairWeapon* GetPresentationWeapon() const;
	UFUNCTION(BlueprintCallable) void Equip(int32 Index);
	void Cycle();
 void EquipSlot(int32 Slot);
 void ApplyClass();
 /** Equips two inventory weapons (first model of each type, standard parts) and a lethal, then restocks. */
 void ApplyLoadout(int32 Primary,int32 Secondary,ECrosshairLethalType Lethal);
 /** Equips a class: weapon types, models, attachments and lethal, all made legal first. Does not touch saved settings. */
 void ApplyLoadout(const FCrosshairClass& Class);
 /** Other models of each weapon type (copied from the soldier's WeaponVariants). */
 UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UCrosshairWeaponDefinition>> Variants;
 UCrosshairWeaponDefinition* GetVariant(int32 Type,int32 Variant) const;
 int32 GetVariantCount(int32 Type) const;
 int32 PrimaryIndex=0,SecondaryIndex=1;
	void ResetWeapons();
	UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<TObjectPtr<UCrosshairWeaponDefinition>> Loadout;
	UPROPERTY(Replicated, BlueprintReadOnly) TArray<TObjectPtr<ACrosshairWeapon>> Weapons;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 ActiveIndex = 0;
};
