#include "CrosshairWeapon.h"
#include "CrosshairThrowable.h"
#include "CrosshairCharacter.h"
#include "CrosshairData.h"
#include "CrosshairDummy.h"
#include "CrosshairWindow.h"
#include "CrosshairBallistics.h"
#include "CrosshairReplaySubsystem.h"
#include "CrosshairMatch.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/DemoNetDriver.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"

ACrosshairWeapon::ACrosshairWeapon()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(60);
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Weapon mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	PresentationMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Authored weapon model"));
	PresentationMesh->SetupAttachment(Mesh);
	PresentationMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PresentationMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	for (int32 i = 0; i < 19; ++i)
	{
		UStaticMeshComponent* Detail = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("SightDetail%d"), i));
		Detail->SetupAttachment(Mesh);
		Detail->SetStaticMesh(i == 16 ? Sphere.Object : (i < 2 || i == 11 || i == 12 || i >= 17 ? Cylinder.Object : Cube.Object));
		Detail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Detail->SetCastShadow(false);
		Details.Add(Detail);
	}
	for (int32 i = 0; i < int32(ECrosshairWeaponPart::Count); ++i)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("AttachmentPart%d"), i));
		Part->SetupAttachment(PresentationMesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetVisibility(false);
		AttachmentParts.Add(Part);
	}
}

namespace CrosshairWeaponCatalog
{
	namespace
	{
		const ACrosshairCharacter* Source(const UObject* Context)
		{
			if (const auto* Pawn = Cast<ACrosshairCharacter>(Context)) return Pawn;
			if (const auto* PC = Cast<APlayerController>(Context)) if (const auto* Pawn = Cast<ACrosshairCharacter>(PC->GetPawn())) return Pawn;
			if (const auto* Component = Cast<UActorComponent>(Context)) if (const auto* Pawn = Cast<ACrosshairCharacter>(Component->GetOwner())) return Pawn;
			// No soldier (lobby, killcam, main menu before spawning): the practice soldier Blueprint's defaults.
			static TWeakObjectPtr<UClass> Practice;
			if (!Practice.IsValid()) Practice = LoadClass<ACrosshairCharacter>(nullptr, TEXT("/Game/Crosshair/Player/BP_PracticeCharacter.BP_PracticeCharacter_C"));
			return Practice.IsValid() ? Practice->GetDefaultObject<ACrosshairCharacter>() : nullptr;
		}
		UCrosshairWeaponDefinition* FindIn(const TArray<TObjectPtr<UCrosshairWeaponDefinition>>& Loadout, const TArray<TObjectPtr<UCrosshairWeaponDefinition>>& Variants, int32 Type, int32 Variant)
		{
			if (!Loadout.IsValidIndex(Type)) return nullptr;
			if (Variant <= 0) return Loadout[Type];
			int32 Seen = 0;
			for (UCrosshairWeaponDefinition* Other : Variants)
				if (Other && Other->Category == Type && ++Seen == Variant) return Other;
			return Loadout[Type];
		}
		int32 CountIn(const TArray<TObjectPtr<UCrosshairWeaponDefinition>>& Loadout, const TArray<TObjectPtr<UCrosshairWeaponDefinition>>& Variants, int32 Type)
		{
			if (!Loadout.IsValidIndex(Type)) return 1;
			int32 Count = 1;
			for (const UCrosshairWeaponDefinition* Other : Variants) Count += Other && Other->Category == Type;
			return Count;
		}
	}
	UCrosshairWeaponDefinition* Find(const UObject* Context, int32 Type, int32 Variant)
	{
		const ACrosshairCharacter* From = Source(Context);
		return From ? FindIn(From->DefaultLoadout, From->WeaponVariants, Type, Variant) : nullptr;
	}
	int32 VariantCount(const UObject* Context, int32 Type)
	{
		const ACrosshairCharacter* From = Source(Context);
		return From ? CountIn(From->DefaultLoadout, From->WeaponVariants, Type) : 1;
	}
	TArray<int32> VariantCounts(const UObject* Context)
	{
		TArray<int32> Counts;
		for (int32 Type = 0; Type <= CrosshairLoadoutRules::Pistol; ++Type) Counts.Add(VariantCount(Context, Type));
		return Counts;
	}
	UStaticMesh* PartMesh(ECrosshairWeaponPart Part)
	{
		static const TCHAR* Names[] = {TEXT("Scope"), TEXT("RedDot"), TEXT("Suppressor"), TEXT("MuzzleBrake"), TEXT("LongBarrel"), TEXT("ExtendedMag"),
			TEXT("DualMag"), TEXT("Foregrip"), TEXT("Laser"), TEXT("LightStock"), TEXT("HeavyStock")};
		static_assert(UE_ARRAY_COUNT(Names) == int32(ECrosshairWeaponPart::Count), "One model per part");
		// Kept loaded for the session (rooted): parts swap often and are tiny.
		static UStaticMesh* Loaded[UE_ARRAY_COUNT(Names)] = {};
		const int32 Index = int32(Part);
		if (Index < 0 || Index >= int32(ECrosshairWeaponPart::Count)) return nullptr;
		if (!Loaded[Index])
			if ((Loaded[Index] = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Crosshair/Weapons/Attachments/SM_Att_%s.SM_Att_%s"), Names[Index], Names[Index])))) Loaded[Index]->AddToRoot();
		return Loaded[Index];
	}
	TArray<FCrosshairPartPlacement> Placements(const UCrosshairWeaponDefinition& W)
	{
		using namespace CrosshairAttachmentRules;
		const FCrosshairAttachments& A = W.AppliedAttachments;
		const FKind Kind = KindOf(W);
		TArray<FCrosshairPartPlacement> Parts;
		auto Add = [&Parts](ECrosshairWeaponPart Part, const FVector& Location, float Scale = 1.f) { Parts.Add({Part, Location, Scale}); };
		if (W.AimStyle == ECrosshairAimStyle::Scope) Add(ECrosshairWeaponPart::Scope, W.OpticMount);
		else if (W.AimStyle == ECrosshairAimStyle::RedDot) Add(ECrosshairWeaponPart::RedDot, W.OpticMount);
		const float Extension = A.Barrel == 1 ? LongBarrelLength : 0.f;
		if (A.Barrel == 1) Add(ECrosshairWeaponPart::LongBarrel, W.MuzzleMount);
		if (A.Muzzle == 1) Add(ECrosshairWeaponPart::Suppressor, W.MuzzleMount + FVector(Extension, 0, 0), Kind.bSidearm ? .75f : 1.f);
		else if (A.Muzzle == 2) Add(ECrosshairWeaponPart::MuzzleBrake, W.MuzzleMount + FVector(Extension, 0, 0), Kind.bSidearm ? .75f : 1.f);
		if (A.Magazine == 1) Add(ECrosshairWeaponPart::ExtendedMag, W.MagazineMount, W.MagazineScale);
		else if (A.Magazine == 2) Add(ECrosshairWeaponPart::DualMag, W.MagazineMount, W.MagazineScale);
		if (A.Underbarrel == 1 && !Kind.bSidearm) Add(ECrosshairWeaponPart::Foregrip, W.UnderbarrelMount);
		else if (A.Underbarrel == 2) Add(ECrosshairWeaponPart::Laser, W.UnderbarrelMount);
		if (A.Stock == 1 && !Kind.bSidearm) Add(ECrosshairWeaponPart::LightStock, W.StockMount);
		else if (A.Stock == 2 && !Kind.bSidearm) Add(ECrosshairWeaponPart::HeavyStock, W.StockMount);
		return Parts;
	}
	UCrosshairWeaponDefinition* Build(UCrosshairWeaponDefinition* Base, const FCrosshairAttachments& Attachments)
	{
		if (!Base) return nullptr;
		static TMap<FString, UCrosshairWeaponDefinition*> Built;
		const FString Key = FString::Printf(TEXT("%s|%d%d%d%d%d%d"), *Base->GetPathName(), Attachments.Optic, Attachments.Muzzle, Attachments.Barrel,
			Attachments.Magazine, Attachments.Underbarrel, Attachments.Stock);
		if (UCrosshairWeaponDefinition* const* Found = Built.Find(Key); Found && IsValid(*Found)) return *Found;
		// A transient copy: the asset itself stays untouched, so every soldier can carry it with different parts.
		auto* Weapon = NewObject<UCrosshairWeaponDefinition>(GetTransientPackage(), NAME_None, RF_Transient, Base);
		Weapon->SourceDefinition = Base;
		CrosshairAttachmentRules::Apply(*Weapon, Attachments, CrosshairAttachmentRules::KindOf(*Base));
		Weapon->AddToRoot();
		Built.Add(Key, Weapon);
		return Weapon;
	}
}
void ACrosshairWeapon::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Definition();
	// Reuse the local color-parameter material for dark metal prototype sights.
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Crosshair/Targets/M_Target.M_Target")))
		for (int32 i = 0; i < Details.Num(); ++i)
		{
			UStaticMeshComponent* Detail = Details[i];
			Detail->SetMaterial(0, Material);
			if (UMaterialInstanceDynamic* Metal = Detail->CreateAndSetMaterialInstanceDynamic(0))
				Metal->SetVectorParameterValue(TEXT("Color"), i >= 6 && i <= 8 ? FLinearColor(.055f,.075f,.045f) : (i == 18 ? FLinearColor(.025f,.10f,.16f) : FLinearColor(.025f,.03f,.04f)));
		}
	OnRep_Skin();
}
void ACrosshairWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACrosshairWeapon, BaseDefinition);
	DOREPLIFETIME(ACrosshairWeapon, Attachments);
	DOREPLIFETIME(ACrosshairWeapon, SkinId);
	DOREPLIFETIME(ACrosshairWeapon, Ammo);
	DOREPLIFETIME(ACrosshairWeapon, bReloading);
	DOREPLIFETIME(ACrosshairWeapon, bEquipped);
 DOREPLIFETIME(ACrosshairWeapon,bStowing); DOREPLIFETIME(ACrosshairWeapon,bHolstered);
 DOREPLIFETIME(ACrosshairWeapon,StowStartedAt); DOREPLIFETIME(ACrosshairWeapon,DrawStartedAt);
	DOREPLIFETIME(ACrosshairWeapon, ReloadStartedAt);
	DOREPLIFETIME(ACrosshairWeapon, LastImpact);
	DOREPLIFETIME(ACrosshairWeapon, ShotSequence);
}
void ACrosshairWeapon::Initialize(UCrosshairWeaponDefinition* InDefinition)
{
	Configure(InDefinition, FCrosshairAttachments());
}
void ACrosshairWeapon::Configure(UCrosshairWeaponDefinition* InBase, const FCrosshairAttachments& InAttachments)
{
	FCrosshairAttachments Legal = InAttachments;
	if (InBase) CrosshairAttachmentRules::Sanitize(Legal, CrosshairAttachmentRules::KindOf(*InBase));
	const bool bNewModel = InBase != BaseDefinition;
	BaseDefinition = InBase;
	Attachments = Legal;
	// Each model keeps its own saved camo.
	if (BaseDefinition && (bNewModel || !Definition))
		SkinId = GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>()->GetSettings().WeaponSkins.FindRef(BaseDefinition->GetFName());
	OnRep_Definition();
	ResetWeapon();
	ForceNetUpdate();
}
void ACrosshairWeapon::OnRep_Definition()
{
	if (BaseDefinition && (!Definition || Definition->SourceDefinition != BaseDefinition || Definition->AppliedAttachments != Attachments))
		Definition = CrosshairWeaponCatalog::Build(BaseDefinition, Attachments);
	if (Definition)
	{
		Mesh->SetSkeletalMesh(Definition->Mesh);
		PresentationMesh->SetStaticMesh(Definition->PresentationMesh);
		PresentationMesh->SetRelativeRotation(Definition->MeshRotation.Quaternion().Inverse());
	}
	OnRep_Skin();
}
void ACrosshairWeapon::OnRep_Skin()
{
	if (!Definition) return;
	const FCrosshairWeaponSkin* Skin = Definition->Skins.FindByPredicate([this](const FCrosshairWeaponSkin& Item) { return Item.Id == SkinId; });
	if (Definition->Mesh)
		for (int32 i=0; i<Definition->Mesh->GetMaterials().Num(); ++i)
			Mesh->SetMaterial(i, Skin && Skin->Materials.IsValidIndex(i) && Skin->Materials[i] ? Skin->Materials[i].Get() : Definition->Mesh->GetMaterials()[i].MaterialInterface.Get());
	if (Definition->PresentationMesh)
		for (int32 i=0; i<Definition->PresentationMesh->GetStaticMaterials().Num(); ++i)
			PresentationMesh->SetMaterial(i, Skin && Skin->Materials.IsValidIndex(i) && Skin->Materials[i] ? Skin->Materials[i].Get() : Definition->PresentationMesh->GetStaticMaterials()[i].MaterialInterface.Get());
	for (int32 i=6; i<=8; ++i)
	{
		// Stock/fore-end surfaces on the prototype use the same camo as authored models.
		if (Skin && !Skin->Materials.IsEmpty() && Skin->Materials[0])
			Details[i]->SetMaterial(0, Skin->Materials[0]);
		else if (auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Crosshair/Targets/M_Target.M_Target")))
		{
			auto* Material = UMaterialInstanceDynamic::Create(Base, this);
			Material->SetVectorParameterValue(TEXT("Color"), Skin ? Skin->StockColor : FLinearColor(.055f,.075f,.045f));
			Details[i]->SetMaterial(0, Material);
		}
	}
}
bool ACrosshairWeapon::SetSkin(FName Id)
{
	if (!HasAuthority() || !Definition || (GetWorld()->GetDemoNetDriver() && GetWorld()->GetDemoNetDriver()->IsPlaying())) return false;
	if (!Id.IsNone() && !Definition->Skins.ContainsByPredicate([Id](const FCrosshairWeaponSkin& Item) { return Item.Id == Id; })) return false;
	SkinId = Id;
	OnRep_Skin();
	auto* Replay = GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>();
	Replay->GetSettings().WeaponSkins.Add((BaseDefinition ? BaseDefinition.Get() : Definition.Get())->GetFName(), SkinId);
	Replay->SaveSettings();
	ForceNetUpdate();
	return true;
}
void ACrosshairWeapon::CycleSkin(int32 Direction)
{
	if (!Definition) return;
	int32 Index = Definition->Skins.IndexOfByPredicate([this](const FCrosshairWeaponSkin& Item) { return Item.Id == SkinId; }) + 1;
	const int32 Count = Definition->Skins.Num() + 1; // zero is the original finish
	Index = (Index + Direction % Count + Count) % Count;
	SetSkin(Index == 0 ? NAME_None : Definition->Skins[Index-1].Id);
}
FText ACrosshairWeapon::GetSkinName() const
{
	if (Definition)
		if (const auto* Skin = Definition->Skins.FindByPredicate([this](const FCrosshairWeaponSkin& Item) { return Item.Id == SkinId; })) return Skin->DisplayName;
	return FText::FromString(TEXT("Original"));
}
void ACrosshairWeapon::SetEquipped(bool Equipped)
{
	bEquipped = Equipped;
 bStowing=false; bHolstered=false; DrawStartedAt=-1000;
	StopFire();
	// Cancelling a reload never transfers ammunition; only a finished reload does.
	bReloading = false;
	if (Equipped && Definition) NextShotAt = FMath::Max(NextShotAt, GetWorld()->GetTimeSeconds() + Definition->EquipSeconds);
	SetActorHiddenInGame(!Equipped);
}
void ACrosshairWeapon::BeginStow()
{ bStowing=true; bHolstered=false; StowStartedAt=GetSharedTime(); }
void ACrosshairWeapon::BeginDraw(float Delay)
{ DrawStartedAt=GetSharedTime()+Delay; NextShotAt=FMath::Max(NextShotAt,double(DrawStartedAt+FMath::Max(.05f,Definition->DrawSeconds))); }
float ACrosshairWeapon::GetSharedTime() const
{
 // Replay playback keeps the world's own clock, as recorded.
 const AGameStateBase* State=GetWorld()->GetGameState();
 const bool Playback=GetWorld()->GetDemoNetDriver() && GetWorld()->GetDemoNetDriver()->IsPlaying();
 return State && !Playback ? float(State->GetServerWorldTimeSeconds()) : GetWorld()->GetTimeSeconds();
}
bool ACrosshairWeapon::IsSwitching() const
{ return Definition && (bStowing || (bEquipped && GetSharedTime()<DrawStartedAt+FMath::Max(.05f,Definition->DrawSeconds))); }
void ACrosshairWeapon::UpdateCarry()
{
 auto* P=Cast<ACrosshairCharacter>(GetOwner()); if (!P || !Definition) return;
 const float Now=GetSharedTime();
 // Finishing a stow is the host's decision for every soldier (joined players' included); clients receive it.
 // A client cannot work it out: it does not know which inventory slots the class uses.
 if (HasAuthority() && bStowing && Now>=StowStartedAt+FMath::Max(.05f,Definition->StowSeconds) && !P->IsReplayPlayback())
 { bStowing=false; bHolstered=(P->Inventory->Weapons.IsValidIndex(P->Inventory->PrimaryIndex) && P->Inventory->Weapons[P->Inventory->PrimaryIndex]==this) || (P->Inventory->Weapons.IsValidIndex(P->Inventory->SecondaryIndex) && P->Inventory->Weapons[P->Inventory->SecondaryIndex]==this); }
 if (P->UsesWorldPresentation())
 {
  // Third-person carry for bots and other players: the equipped weapon sits in the soldier's right hand.
  USkeletalMeshComponent* Body=P->GetMesh();
  const FName Socket=Body->DoesSocketExist(TEXT("HandGrip_R")) ? FName(TEXT("HandGrip_R")) : FName(TEXT("hand_r"));
  if (Mesh->GetAttachParent()!=Body || Mesh->GetAttachSocketName()!=Socket) AttachToComponent(Body,FAttachmentTransformRules::SnapToTargetNotIncludingScale,Socket);
  Mesh->SetRelativeLocationAndRotation(FVector::ZeroVector,Definition->MeshRotation);
  const bool Authored=Definition->PresentationMesh!=nullptr;
  PresentationMesh->SetOwnerNoSee(false); PresentationMesh->SetVisibility(Authored);
  Mesh->SetVisibility(!Authored);
  for (UStaticMeshComponent* Detail:Details) Detail->SetVisibility(false);
  SetActorHiddenInGame(!bEquipped || P->Health->bDead);
  UpdateAttachmentParts();
  return;
 }
 if (bHolstered)
 {
  if (Mesh->GetAttachParent()!=P->GetCapsuleComponent()) AttachToComponent(P->GetCapsuleComponent(),FAttachmentTransformRules::SnapToTargetNotIncludingScale);
  Mesh->SetRelativeLocationAndRotation(FVector(-26,-12,5),FRotator(75,0,0).Quaternion()*Definition->MeshRotation.Quaternion());
  PresentationMesh->SetVisibility(Definition->PresentationMesh!=nullptr); PresentationMesh->SetOwnerNoSee(true);
  Mesh->SetVisibility(!Definition->PresentationMesh); for (UStaticMeshComponent* Detail:Details) Detail->SetVisibility(false);
 }
 else if (bEquipped || bStowing)
 {
  if (Mesh->GetAttachParent()!=P->GetFirstPersonCameraComponent()) AttachToComponent(P->GetFirstPersonCameraComponent(),FAttachmentTransformRules::SnapToTargetNotIncludingScale);
  PresentationMesh->SetOwnerNoSee(false);
 }
 SetActorHiddenInGame(!(bEquipped || bStowing || bHolstered) || (bEquipped && Now<DrawStartedAt) || ((bEquipped || bStowing) && P->Lethals->IsHolding()));
 UpdateAttachmentParts();
}
void ACrosshairWeapon::UpdateAttachmentParts()
{
 // Parts ride the presentation model: same visibility, same owner-only hiding (holstered on the back).
 const TArray<FCrosshairPartPlacement> Placements=Definition ? CrosshairWeaponCatalog::Placements(*Definition) : TArray<FCrosshairPartPlacement>();
 const bool bModelVisible=PresentationMesh->IsVisible() && PresentationMesh->GetStaticMesh()!=nullptr;
 for (int32 i=0;i<AttachmentParts.Num();++i)
 {
  UStaticMeshComponent* Part=AttachmentParts[i];
  const FCrosshairPartPlacement* Placement=Placements.FindByPredicate([i](const FCrosshairPartPlacement& P) { return int32(P.Part)==i; });
  UStaticMesh* PartModel=Placement ? CrosshairWeaponCatalog::PartMesh(Placement->Part) : nullptr;
  if (Part->GetStaticMesh()!=PartModel) Part->SetStaticMesh(PartModel);
  if (Placement)
  {
   Part->SetRelativeLocation(Placement->Location);
   Part->SetRelativeScale3D(FVector(Placement->Scale));
  }
  Part->SetOwnerNoSee(PresentationMesh->bOwnerNoSee);
  Part->SetVisibility(bModelVisible && PartModel!=nullptr);
 }
}
void ACrosshairWeapon::ResetWeapon()
{
	StopFire();
	bReloading = false;
	Ammo = Definition ? FMath::Max(1, Definition->MagazineSize) : 0;
	NextShotAt = GetWorld()->GetTimeSeconds();
	Kick = 0;
}
void ACrosshairWeapon::StartFire()
{
	bTriggerHeld = true;
	TryFire();
}
void ACrosshairWeapon::StopFire() { bTriggerHeld = false; }
void ACrosshairWeapon::Reload()
{
 if (IsSwitching()) return;
	if (!Definition || bReloading || !bEquipped || Ammo >= Definition->MagazineSize) return;
	StopFire();
	bReloading = true;
	ReloadStartedAt = GetSharedTime();
	ReloadEndsAt = ReloadStartedAt + FMath::Max(0.1f, Definition->ReloadSeconds);
}
void ACrosshairWeapon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Kick = FMath::FInterpTo(Kick, 0, DeltaSeconds, 14);
	UpdateCarry();
	if (!HasAuthority() || (GetWorld()->GetDemoNetDriver() && GetWorld()->GetDemoNetDriver()->IsPlaying())) return;
	if (bReloading && GetWorld()->GetTimeSeconds() >= ReloadEndsAt)
	{
		Ammo = Definition ? FMath::Max(1, Definition->MagazineSize) : 0;
		bReloading = false;
	}
	if (bTriggerHeld && Definition && Definition->bAutomatic) TryFire();
}
void ACrosshairWeapon::TryFire()
{
	ACrosshairCharacter* Player = Cast<ACrosshairCharacter>(GetOwner());
	if (!HasAuthority() || !Player || !Definition || !bEquipped || !Player->CanAct() || Player->IsReplayPlayback()) return;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!CrosshairRules::CanFire(Ammo, bReloading, Now, NextShotAt)) return;
	--Ammo;
	NextShotAt = Now + FMath::Max(0.03f, Definition->ShotInterval);
	const UCameraComponent* Camera = Player->GetFirstPersonCameraComponent();
	// The camera only follows control rotation when it is someone's view. Bots and remote players
	// therefore aim from their eyes along the controller rotation.
	const bool bWorldView = Player->UsesWorldPresentation();
	const FRotationMatrix Aim(bWorldView ? Player->GetControlRotation() : Camera->GetComponentRotation());
	const FVector Forward = Aim.GetUnitAxis(EAxis::X), Right = Aim.GetUnitAxis(EAxis::Y), Up = Aim.GetUnitAxis(EAxis::Z);
	const float Spread = FMath::Lerp(Definition->HipSpreadDegrees, Definition->AimSpreadDegrees, Player->GetAimAlpha());
	const FVector Direction = FMath::VRandCone(Forward, FMath::DegreesToRadians(Spread));
	const FVector Start = bWorldView ? Player->GetPawnViewLocation() : Camera->GetComponentLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairShot), true, Player);
	Params.AddIgnoredActor(this);
	const FVector TraceEnd = Start + Direction * Definition->Range;
	const FVector Muzzle = Start + Forward*40 + Right*10 - Up*10;
	FHitResult CameraHit,NearHit,MuzzleHit;
	const bool NearBlocked=GetWorld()->LineTraceSingleByChannel(NearHit,Start,Muzzle,ECC_Visibility,Params);
	GetWorld()->LineTraceSingleByChannel(CameraHit,Start,TraceEnd,ECC_Visibility,Params);
	float PreviewScale=1; int32 PreviewLayers=0;
	// Resolve camera aim without breaking panes, then verify the actual barrel
	// path. A close pane must not deflect the muzzle ray away from the target.
	if (!NearBlocked) CameraHit=CrosshairBallistics::ContinueShot(GetWorld(),CameraHit,Direction,TraceEnd,Params,Definition,true,PreviewScale,PreviewLayers,true);
	const FVector AimPoint=CameraHit.bBlockingHit ? CameraHit.ImpactPoint : TraceEnd;
	const bool MuzzleBlocked=GetWorld()->LineTraceSingleByChannel(MuzzleHit,Muzzle,AimPoint,ECC_Visibility,Params);
	FHitResult Hit=NearBlocked ? NearHit : (MuzzleBlocked ? MuzzleHit : CameraHit);
	const FVector BulletDirection=(AimPoint-Muzzle).GetSafeNormal();
	float DamageScale=1; int32 PenetratedLayers=0;
	Hit=CrosshairBallistics::ContinueShot(GetWorld(),Hit,NearBlocked ? Direction : BulletDirection,
		Muzzle+BulletDirection*Definition->Range,Params,Definition,!NearBlocked,DamageScale,PenetratedLayers);
	LastImpact = Hit.bBlockingHit ? Hit.ImpactPoint : AimPoint;
	++ShotSequence;
	OnRep_Shot();
	// A LAN client owns its view rotation, so its recoil is applied on its machine (OnRep_Shot).
	if (Player->IsLocallyControlled()) Player->ApplyRecoil(Definition->RecoilDegrees);
	if (ACrosshairDummy* Dummy = Cast<ACrosshairDummy>(Hit.GetActor()))
	{
		if (UGameplayStatics::ApplyPointDamage(Dummy, (Dummy->IsHeadHit(Hit) ? Definition->HeadDamage : Definition->BodyDamage)*DamageScale, Direction, Hit, Player->GetController(), this, nullptr) > 0) Player->TargetHit(Dummy,Dummy->IsHeadHit(Hit),PenetratedLayers>0);
	}
	else if (ACrosshairCharacter* Victim = Cast<ACrosshairCharacter>(Hit.GetActor()))
	{
		// Match combat: the weapon's match damage profile (range falloff, head and limb multipliers), with wallbang scaling.
		const CrosshairRules::EHitZone Zone = Hit.GetComponent() == Victim->GetMesh() ? CrosshairRules::ZoneForBone(Hit.BoneName) : CrosshairRules::EHitZone::Body;
		const bool bHead = Zone == CrosshairRules::EHitZone::Head;
		const float Amount = CrosshairRules::MatchDamage(*Definition, FVector::Dist(Start, Hit.ImpactPoint), Zone) * DamageScale;
		if (Victim->Health->ApplyDamage(Amount, Player->GetController(), this, bHead, Definition->DisplayName.ToString()) > 0)
		{
			Player->TargetHit(nullptr, bHead, PenetratedLayers > 0);
			if (Victim->Health->bDead) Player->RecordMatchKill(Victim, bHead, PenetratedLayers > 0, Definition->DisplayName.ToString(), Definition->AimStyle == ECrosshairAimStyle::Scope, false);
		}
	}
	ForceNetUpdate();
}
void ACrosshairWeapon::OnRep_Shot()
{
	if (ShotSequence <= PresentedShot) { PresentedShot = ShotSequence; return; }
	const int32 NewShots = ShotSequence - PresentedShot;
	PresentedShot = ShotSequence;
	// LAN client: the host fired for us; kick our own view once per shot fired since the last update.
	if (auto* Shooter = Cast<ACrosshairCharacter>(GetOwner()); Shooter && !HasAuthority() && Shooter->IsLocallyControlled() && Definition)
		Shooter->ApplyRecoil(Definition->RecoilDegrees * NewShots);
	Kick = 5;
	// A suppressor muffles the report: quieter and lower.
	if (Definition && Definition->FireSound) UGameplayStatics::PlaySoundAtLocation(this, Definition->FireSound, GetActorLocation(), Definition->bSuppressed ? 0.12f : 0.35f, Definition->bSuppressed ? 0.7f : 1.f);
	DrawDebugPoint(GetWorld(), LastImpact, 10.f, FColor(255, 190, 80), false, 0.15f);
}
void ACrosshairWeapon::UpdatePresentation(float AimAlpha)
{
	if (!Definition) return;
	FVector Offset = FMath::Lerp(Definition->HipOffset, Definition->AimOffset, IsSwitching() ? 0.f : AimAlpha);
	Offset.X -= Kick;
	FRotator Rotation = Definition->MeshRotation;
	if (bReloading)
	{
		const float Phase = FMath::Clamp((GetSharedTime() - ReloadStartedAt) / FMath::Max(0.1f, Definition->ReloadSeconds), 0.f, 1.f);
		Offset.Z -= FMath::Sin(Phase * PI) * 20;
		Rotation.Roll += FMath::Sin(Phase * PI) * 30;
	}
	// Sprint carry: the gun swings low and across the chest.
	if (const auto* Runner=Cast<ACrosshairCharacter>(GetOwner()))
	{
		const float Carry=Runner->GetSprintAlpha()*(1.f-AimAlpha);
		Offset+=FVector(-6,3,-7)*Carry;
		Rotation.Yaw+=12*Carry; Rotation.Roll+=-14*Carry;
		// Slide: pulled in and canted. Dive: thrust out ahead of the body.
		const float Slide=Runner->GetSlideView()*(1.f-AimAlpha),Dive=Runner->GetDiveView()*(1.f-AimAlpha);
		Offset+=FVector(-5,7,-6)*Slide+FVector(12,-2,-4)*Dive;
		Rotation.Roll+=-16*Slide; Rotation.Pitch+=6*Slide-8*Dive;
	}
	const float Now=GetSharedTime();
 if (bStowing)
 {
  const float T=FMath::Clamp((Now-StowStartedAt)/FMath::Max(.05f,Definition->StowSeconds),0.f,1.f); const float Smooth=T*T*(3-2*T);
  Offset+=FVector(-55,42,15)*Smooth;
  Rotation=FRotator(FQuat::Slerp(Definition->MeshRotation.Quaternion(),(FRotator(55,40,-25).Quaternion()*Definition->MeshRotation.Quaternion()),Smooth));
 }
 else if (bEquipped)
 {
  const float T=FMath::Clamp((Now-DrawStartedAt)/FMath::Max(.05f,Definition->DrawSeconds),0.f,1.f); const float Remaining=1-T*T*(3-2*T);
  Offset+=FVector(-25,24,-45)*Remaining; Rotation=FRotator(FQuat::Slerp(Rotation.Quaternion(),FRotator(-35,15,20).Quaternion()*Rotation.Quaternion(),Remaining));
 }
 Mesh->SetRelativeLocationAndRotation(Offset, Rotation);
	const bool Scoped = Definition->AimStyle == ECrosshairAimStyle::Scope;
	const bool ScopeView = Scoped && AimAlpha >= .95f && !IsSwitching();
	// Authored models share the root transform with the hands; scope view hides the model.
	const bool Authored = Definition->PresentationMesh != nullptr;
	Mesh->SetVisibility(!Authored && (!Scoped || !Definition->bUsePrototypeGeometry));
	PresentationMesh->SetVisibility(Authored && (bEquipped || bStowing) && !ScopeView);
	// Dimensions below are in centimetres before conversion to the template mesh's local axes.
	const FVector SniperPositions[] = {
		FVector(-2,0,9), FVector(54,0,1),
		FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector,
		FVector(0,0,0), FVector(23,0,-2), FVector(-21,0,-3), FVector(-33,0,-3),
		FVector(-9,0,-8), FVector(5,0,-8), FVector(12,0,9), FVector(-16,0,9),
		FVector(-10,0,6), FVector(6,0,6), FVector(-5,4,-1), FVector(-5,7,-1),
		FVector(89,0,1), FVector(15.2,0,9)};
	const FVector Scales[] = {
		FVector(.03,.03,.24), FVector(.019,.019,.68),
		FVector(.015,.008,.03), FVector(.015,.008,.03), FVector(.015,.008,.03),
		FVector(.28,.045,.055), FVector(.26,.05,.045), FVector(.24,.055,.085), FVector(.018,.065,.105),
		FVector(.05,.04,.12), FVector(.08,.035,.10), FVector(.052,.052,.06), FVector(.04,.04,.05),
		FVector(.025,.055,.05), FVector(.025,.055,.05), FVector(.02,.055,.012), FVector(.025),
		FVector(.026,.026,.045), FVector(.048,.048,.006)};
	const FVector IronPositions[] = {FVector(55,-.65,-1.5), FVector(55,.65,-1.5), FVector(95,0,-1.5)};
	for (int32 i = 0; i < Details.Num(); ++i)
	{
		const bool IronSight = i >= 2 && i <= 4;
		const bool Visible = !Authored && Definition->bUsePrototypeGeometry && bEquipped && !ScopeView && (IronSight ? !Scoped && AimAlpha >= .95f && !bReloading : Scoped);
		Details[i]->SetVisibility(Visible);
		const FVector LocalOffset = IronSight ? IronPositions[i-2] - Offset : SniperPositions[i];
		Details[i]->SetRelativeLocation(Definition->MeshRotation.UnrotateVector(LocalOffset));
		const bool AlongBarrel = i < 2 || i == 11 || i == 12 || i >= 17;
		const FQuat DetailRotation = AlongBarrel ? FRotator(90,0,0).Quaternion() : (i == 9 ? FRotator(-15,0,0).Quaternion() : FQuat::Identity);
		Details[i]->SetRelativeRotation(Definition->MeshRotation.Quaternion().Inverse() * DetailRotation);
		Details[i]->SetRelativeScale3D(Scales[i]);
	}
	UpdateAttachmentParts();
}

UCrosshairInventoryComponent::UCrosshairInventoryComponent() { SetIsReplicatedByDefault(true); }
void UCrosshairInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UCrosshairInventoryComponent, Weapons);
	DOREPLIFETIME(UCrosshairInventoryComponent, ActiveIndex);
}
void UCrosshairInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	ACrosshairCharacter* Player = Cast<ACrosshairCharacter>(GetOwner());
	if (!Player || !GetOwner()->HasAuthority() || Player->IsReplayPlayback()) return;
	for (UCrosshairWeaponDefinition* Definition : Loadout)
	{
		if (!Definition) continue;
		FActorSpawnParameters Params;
		Params.Owner = Player;
		Params.Instigator = Player;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACrosshairWeapon* Weapon = GetWorld()->SpawnActor<ACrosshairWeapon>(ACrosshairWeapon::StaticClass(), Params);
		if (!Weapon) { UE_LOG(LogTemp, Error, TEXT("Unable to spawn loadout weapon")); continue; }
		Weapon->Initialize(Definition);
		Weapon->AttachToComponent(Player->GetFirstPersonCameraComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Weapon->SetEquipped(false);
		Weapons.Add(Weapon);
	}
	ApplyClass();
}
ACrosshairWeapon* UCrosshairInventoryComponent::GetCurrent() const { return Weapons.IsValidIndex(ActiveIndex) ? Weapons[ActiveIndex].Get() : nullptr; }
ACrosshairWeapon* UCrosshairInventoryComponent::GetPresentationWeapon() const
{ for (ACrosshairWeapon* W:Weapons) if (W && W->bStowing && W->Definition && W->GetSharedTime()<W->StowStartedAt+FMath::Max(.05f,W->Definition->StowSeconds)) return W; return GetCurrent(); }
void UCrosshairInventoryComponent::Equip(int32 Index)
{
 if (!Weapons.IsValidIndex(Index) || (Index==ActiveIndex && GetCurrent() && GetCurrent()->bEquipped)) return;
 auto* Previous=GetCurrent(); auto* P=Cast<ACrosshairCharacter>(GetOwner());
 const bool Animate=P && P->CanAct() && Previous && Previous->bEquipped && Index!=ActiveIndex;
 for (ACrosshairWeapon* W:Weapons) { W->SetEquipped(false); W->bHolstered=(W!=Weapons[Index] && ((Weapons.IsValidIndex(PrimaryIndex) && W==Weapons[PrimaryIndex]) || (Weapons.IsValidIndex(SecondaryIndex) && W==Weapons[SecondaryIndex]))); }
 ActiveIndex=Index; GetCurrent()->SetEquipped(true);
 if (Animate) { Previous->BeginStow(); GetCurrent()->BeginDraw(FMath::Max(.05f,Previous->Definition->StowSeconds)); }
 for (ACrosshairWeapon* W:Weapons) W->UpdateCarry();
}
void UCrosshairInventoryComponent::Cycle() { EquipSlot(ActiveIndex==PrimaryIndex ? 1 : 0); }
void UCrosshairInventoryComponent::EquipSlot(int32 Slot) { Equip(Slot==0 ? PrimaryIndex : SecondaryIndex); }
void UCrosshairInventoryComponent::ApplyClass()
{
 auto* Player=Cast<ACrosshairCharacter>(GetOwner());
 if (!Player || Player->IsReplayPlayback()) return;
 auto* Replay=Player->GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>();
 auto& S=Replay->GetSettings();
 if (!S.Classes.IsValidIndex(S.ActiveClass)) return;
 const auto& C=S.Classes[S.ActiveClass]; S.LethalType=C.Lethal;
 ApplyLoadout(C);
}
void UCrosshairInventoryComponent::ApplyLoadout(int32 Primary,int32 Secondary,ECrosshairLethalType Lethal)
{
 FCrosshairClass Class; Class.Primary=Primary; Class.Secondary=Secondary; Class.Lethal=Lethal;
 ApplyLoadout(Class);
}
UCrosshairWeaponDefinition* UCrosshairInventoryComponent::GetVariant(int32 Type,int32 Variant) const
{
 if (!Loadout.IsValidIndex(Type)) return nullptr;
 int32 Seen=0;
 if (Variant>0) for (UCrosshairWeaponDefinition* Other:Variants) if (Other && Other->Category==Type && ++Seen==Variant) return Other;
 return Loadout[Type];
}
int32 UCrosshairInventoryComponent::GetVariantCount(int32 Type) const
{
 int32 Count=1;
 for (const UCrosshairWeaponDefinition* Other:Variants) Count+=Other && Other->Category==Type;
 return Count;
}
void UCrosshairInventoryComponent::ApplyLoadout(const FCrosshairClass& Class)
{
 auto* Player=Cast<ACrosshairCharacter>(GetOwner());
 if (!Player || Player->IsReplayPlayback()) return;
 Player->StopActions();
 // The single place every loadout passes through: menus, saves, bots and LAN clients alike. Types, models and
 // attachments are all made legal here, so a joined player cannot request an illegal class.
 int32 Primary=Class.Primary,Secondary=Class.Secondary;
 if (Weapons.Num()>CrosshairLoadoutRules::Pistol) CrosshairLoadoutRules::Sanitize(Primary,Secondary);
 PrimaryIndex=Primary; SecondaryIndex=Secondary;
 auto Fit=[this](int32 Type,int32 Variant,const FCrosshairAttachments& Parts)
 {
  if (!Weapons.IsValidIndex(Type) || !Weapons[Type]) return;
  UCrosshairWeaponDefinition* Base=GetVariant(Type,FMath::Clamp(Variant,0,GetVariantCount(Type)-1));
  if (Base) Weapons[Type]->Configure(Base,Parts);
 };
 // A type replaced by Sanitize gets its first model with standard parts.
 const bool bPrimaryKept=Primary==Class.Primary, bSecondaryKept=Secondary==Class.Secondary;
 Fit(Primary,bPrimaryKept ? Class.PrimaryVariant : 0,bPrimaryKept ? Class.PrimaryAttachments : FCrosshairAttachments());
 if (Secondary!=Primary) Fit(Secondary,bSecondaryKept ? Class.SecondaryVariant : 0,bSecondaryKept ? Class.SecondaryAttachments : FCrosshairAttachments());
 Player->Lethals->Selected=Class.Lethal==ECrosshairLethalType::Tomahawk ? ECrosshairLethalType::Tomahawk : ECrosshairLethalType::Frag;
 ResetWeapons(); Player->Lethals->Reset(); EquipSlot(0);
}
void UCrosshairInventoryComponent::ResetWeapons() { for (ACrosshairWeapon* Weapon : Weapons) if (Weapon) { Weapon->ResetWeapon(); Weapon->SetEquipped(false); } if (GetCurrent()) Equip(ActiveIndex); }
