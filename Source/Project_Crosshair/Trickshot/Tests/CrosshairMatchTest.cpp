#include "CrosshairMatchTest.h"
#include "../CrosshairBot.h"
#include "../CrosshairCharacter.h"
#include "../CrosshairDummy.h"
#include "../CrosshairGame.h"
#include "../CrosshairMapLibrary.h"
#include "../CrosshairMatch.h"
#include "../CrosshairMatchSession.h"
#include "../CrosshairReplaySubsystem.h"
#include "../CrosshairStartup.h"
#include "../CrosshairWeapon.h"
#include "../CrosshairThrowable.h"
#include "../CrosshairLocomotion.h"
#include "../CrosshairKillcam.h"
#include "Camera/CameraActor.h"
#include "../CrosshairPractice.h"
#include "AIController.h"
#include "../CrosshairEnvironment.h"
#include "../CrosshairGraphics.h"
#include "Scalability.h"
#include "HAL/IConsoleManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/SkeletalMesh.h"
#if WITH_EDITORONLY_DATA
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#endif
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavMesh/RecastNavMesh.h"
#include "../CrosshairStairLinks.h"
#include "Algo/Reverse.h"
#include "GameFramework/WorldSettings.h"
#include "../CrosshairBot.h"
#include "../CrosshairStance.h"
#include "Components/CapsuleComponent.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif

namespace { bool HasMatchTestFlag(const TCHAR* Name) { return FParse::Param(FCommandLine::Get(),Name); } }

bool UCrosshairMatchTest::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
 return false;
#else
 return HasMatchTestFlag(TEXT("CrosshairSmoke")) && (HasMatchTestFlag(TEXT("CrosshairMatchSmoke")) || HasMatchTestFlag(TEXT("CrosshairMatchLayoutProbe")) || HasMatchTestFlag(TEXT("CrosshairLanHost")) || HasMatchTestFlag(TEXT("CrosshairLanClient")) || HasMatchTestFlag(TEXT("CrosshairSoldierProbe")) || HasMatchTestFlag(TEXT("CrosshairGraphicsCheck")) || HasMatchTestFlag(TEXT("CrosshairNavProbe")) || HasMatchTestFlag(TEXT("CrosshairMovementSmoke")) || HasMatchTestFlag(TEXT("CrosshairMovementVisual")) || HasMatchTestFlag(TEXT("CrosshairMenuVisual")) || HasMatchTestFlag(TEXT("CrosshairOnlineHost")) || HasMatchTestFlag(TEXT("CrosshairOnlineClient")));
#endif
}
void UCrosshairMatchTest::Initialize(FSubsystemCollectionBase& Collection)
{
 Super::Initialize(Collection);
 Collection.InitializeDependency<UCrosshairReplaySubsystem>();
 Collection.InitializeDependency<UCrosshairMatchSession>();
 Started=StepStarted=FPlatformTime::Seconds();
}
bool UCrosshairMatchTest::Check(bool Value,const TCHAR* Message)
{
 UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_%s step=%d %s"),Value ? TEXT("PASS") : TEXT("FAIL"),Step,Message);
 if (!Value) { bDone=true; FPlatformMisc::RequestExitWithStatus(false,1); }
 return Value;
}
void UCrosshairMatchTest::Next(int32 NewStep) { Step=NewStep; StepStarted=FPlatformTime::Seconds(); }

void UCrosshairMatchTest::Probe(const TCHAR* Map,FVector2D Center,float HalfSize,float ProbeCellSize)
{
 UWorld* World=GetWorld();
 FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairMatchProbe),true);
 for (TActorIterator<ACrosshairCharacter> It(World);It;++It) Params.AddIgnoredActor(*It);
 const int32 Cells=FMath::CeilToInt(HalfSize*2/ProbeCellSize);
 UE_LOG(LogTemp,Display,TEXT("MATCH_LAYOUT %s GRID x_from=%.0f y_from=%.0f cell=%.0f cells=%d (rows descend in X, columns ascend in Y; metres; ~ steep)"),Map,Center.X+HalfSize,Center.Y-HalfSize,ProbeCellSize,Cells);
 for (int32 Row=0;Row<Cells;++Row)
 {
  const float X=Center.X+HalfSize-(Row+.5f)*ProbeCellSize;
  FString Line;
  for (int32 Col=0;Col<Cells;++Col)
  {
   const float Y=Center.Y-HalfSize+(Col+.5f)*ProbeCellSize;
   FHitResult Hit;
   if (World->LineTraceSingleByChannel(Hit,FVector(X,Y,6000),FVector(X,Y,-6000),ECC_Visibility,Params))
    Line+=FString::Printf(TEXT("%5.1f%s"),Hit.ImpactPoint.Z/100.f,Hit.ImpactNormal.Z<.7f ? TEXT("~") : TEXT(" "));
   else Line+=TEXT("    . ");
  }
  UE_LOG(LogTemp,Display,TEXT("MATCH_LAYOUT %s ROW %7.0f %s"),Map,X,*Line);
 }
 int32 Count=0;
 for (TActorIterator<AStaticMeshActor> It(World);It && Count<250;++It)
 {
  const UStaticMeshComponent* Mesh=It->GetStaticMeshComponent();
  if (!Mesh || !Mesh->GetStaticMesh()) continue;
  const FBoxSphereBounds Bounds=Mesh->Bounds;
  const float Extent=FMath::Max(Bounds.BoxExtent.X,Bounds.BoxExtent.Y);
  if (Extent<250 || Extent>HalfSize || FMath::Abs(Bounds.Origin.X-Center.X)>HalfSize || FMath::Abs(Bounds.Origin.Y-Center.Y)>HalfSize) continue;
  UE_LOG(LogTemp,Display,TEXT("MATCH_LAYOUT %s MESH %s at=(%.0f,%.0f,%.0f) ext=(%.0f,%.0f,%.0f)"),Map,*Mesh->GetStaticMesh()->GetName(),Bounds.Origin.X,Bounds.Origin.Y,Bounds.Origin.Z,Bounds.BoxExtent.X,Bounds.BoxExtent.Y,Bounds.BoxExtent.Z);
  ++Count;
 }
}
void UCrosshairMatchTest::TickProbe()
{
 UWorld* World=GetWorld();
 auto* Library=GetGameInstance()->GetSubsystem<UCrosshairMapLibrary>();
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 const FString MapName=World->GetMapName();
 const APawn* Pawn=World->GetFirstPlayerController() ? World->GetFirstPlayerController()->GetPawn() : nullptr;
 switch (Step)
 {
 case 0: if (Pawn && Elapsed>1) { Library->PlayMap(HasMatchTestFlag(TEXT("CrosshairProbeGridOnly")) ? 2 : 1); Next(HasMatchTestFlag(TEXT("CrosshairProbeGridOnly")) ? 2 : 1); } return;
 case 1:
  if (!Pawn || !MapName.Contains(TEXT("L_Nuketown")) || Elapsed<4) return;
  Probe(TEXT("Nuketown"),FVector2D(-600,1300),4800,200);
  Library->PlayMap(2); Next(2); return;
 case 2:
  if (!Pawn || !MapName.Contains(TEXT("L_Grid")) || Elapsed<4) return;
  // The built area sits inside a much larger snow plane.
  Probe(TEXT("Grid"),FVector2D(1000,-3600),6500,260);
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_LAYOUT_OK")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
 default: return;
 }
}

void UCrosshairMatchTest::ProbeNavFloors(const TCHAR* Map)
{
 UWorld* World=GetWorld();
 auto* Navigation=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
 const auto* Mode=World->GetAuthGameMode<ACrosshairMatchGameMode>();
 if (!Navigation || !Mode || Mode->GetSpawnPoints().IsEmpty()) { UE_LOG(LogTemp,Warning,TEXT("CROSSHAIR_NAV %s has no navigation or spawns"),Map); return; }
 FBox Area(ForceInit);
 for (TActorIterator<ANavMeshBoundsVolume> It(World);It;++It) Area+=It->GetComponentsBoundingBox(true);
 FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairNavProbe),false);
 for (TActorIterator<ACrosshairCharacter> It(World);It;++It) Params.AddIgnoredActor(*It);
 FNavLocation Hub;
 if (!Navigation->ProjectPointToNavigation(Mode->GetSpawnPoints()[0]->GetActorLocation(),Hub,FVector(120,120,250))) { UE_LOG(LogTemp,Warning,TEXT("CROSSHAIR_NAV %s first spawn is off the navmesh"),Map); return; }
 struct FBucket { int32 Floors=0,OnNav=0,Reachable=0,Roam=0; FVector MissedNav=FVector::ZeroVector,MissedPath=FVector::ZeroVector,Reached=FVector::ZeroVector; };
 TMap<int32,FBucket> Buckets;
 const float NavProbeCellSize=75.f;
 for (double X=Area.Min.X;X<=Area.Max.X;X+=NavProbeCellSize)
  for (double Y=Area.Min.Y;Y<=Area.Max.Y;Y+=NavProbeCellSize)
  {
   FVector From(X,Y,Area.Max.Z);
   for (int32 Layer=0;Layer<8;++Layer)
   {
    FHitResult Hit;
    if (!World->LineTraceSingleByChannel(Hit,From,FVector(X,Y,Area.Min.Z),ECC_Visibility,Params)) break;
    From=Hit.ImpactPoint-FVector(0,0,15);
    if (Hit.ImpactNormal.Z<.7f) continue;
    if (World->OverlapBlockingTestByChannel(Hit.ImpactPoint+FVector(0,0,70),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(30.f,60.f),Params)) continue;
    FBucket& B=Buckets.FindOrAdd(FMath::FloorToInt(Hit.ImpactPoint.Z/100.f));
    ++B.Floors;
    FNavLocation On;
    if (!Navigation->ProjectPointToNavigation(Hit.ImpactPoint,On,FVector(45,45,60))) { B.MissedNav=Hit.ImpactPoint; continue; }
    ++B.OnNav;
    FPathFindingQuery Query(nullptr,*Navigation->GetDefaultNavDataInstance(),Hub.Location,On.Location);
    Query.SetAllowPartialPaths(false);
    if (Navigation->TestPathSync(Query)) { ++B.Reachable; B.Reached=Hit.ImpactPoint; }
    else B.MissedPath=Hit.ImpactPoint;
   }
  }
 for (int32 i=0;i<4000;++i)
 {
  FNavLocation Point;
  if (Navigation->GetRandomReachablePointInRadius(Hub.Location,3500.f,Point)) ++Buckets.FindOrAdd(FMath::FloorToInt(Point.Location.Z/100.f)).Roam;
 }
 Buckets.KeySort([](int32 A,int32 B){ return A<B; });
 const ARecastNavMesh* Recast=Cast<ARecastNavMesh>(Navigation->GetDefaultNavDataInstance());
 UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_NAV %s bounds=%s agent r=%.0f h=%.0f step=%.0f slope=%.0f cell=%.0f/%.0f"),Map,*Area.ToString(),Recast ? Recast->AgentRadius : 0.f,Recast ? Recast->AgentHeight : 0.f,Recast ? Recast->GetAgentMaxStepHeight(ENavigationDataResolution::Default) : 0.f,Recast ? Recast->AgentMaxSlope : 0.f,Recast ? Recast->GetCellSize(ENavigationDataResolution::Default) : 0.f,Recast ? Recast->GetCellHeight(ENavigationDataResolution::Default) : 0.f);
 for (const TPair<int32,FBucket>& Pair:Buckets)
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_NAV %s z=%5d floors=%6d onnav=%6d reachable=%6d roam=%5d nonav@%s nopath@%s reach@%s"),Map,Pair.Key*100,Pair.Value.Floors,Pair.Value.OnNav,Pair.Value.Reachable,Pair.Value.Roam,*Pair.Value.MissedNav.ToCompactString(),*Pair.Value.MissedPath.ToCompactString(),*Pair.Value.Reached.ToCompactString());
}
void UCrosshairMatchTest::TickMovement()
{
 UWorld* World=GetWorld();
 auto* Replay=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>();
 auto* PC=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
 auto* Pawn=PC ? Cast<ACrosshairCharacter>(PC->GetPawn()) : nullptr;
 const auto* Mode=World->GetAuthGameMode<ACrosshairMatchGameMode>();
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 const FString MapName=World->GetMapName();
 auto Key=[&](FKey K,EInputEvent Event){ PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Released ? 0.f : 1.f)); };
 auto Tap=[&](FKey K){ Key(K,IE_Pressed); Key(K,IE_Released); };
 auto Bot=[&]()->ACrosshairCharacter*{ for (TActorIterator<ACrosshairCharacter> It(World);It;++It) if (It->IsBot()) return *It; return nullptr; };
 auto Travel=[&](const TCHAR* Map){ FCrosshairBotMatchOptions Options; Options.BotCount=1; Replay->ChangePracticeMap(Map,UCrosshairMatchSession::TravelOptions(Options,false)); };
 auto Half=[&]{ return Pawn->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(); };
 auto Current=[&]{ return Pawn->Stance->GetStance(); };
 // Does a shot along this line, at this height above the floor, strike the soldier's body?
 auto ShotHits=[&](float Height,const FVector& Axis)
 {
  FVector Middle=Pawn->GetActorLocation(); Middle.Z=MoveFloorZ+Height;
  FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairStanceShot),true);
  FHitResult Hit;
  return World->LineTraceSingleByChannel(Hit,Middle-Axis*300.f,Middle+Axis*300.f,ECC_Visibility,Params) && Hit.GetActor()==Pawn;
 };
 auto HeadHeight=[&]{ return float(Pawn->GetMesh()->GetBoneLocation(TEXT("head")).Z-MoveFloorZ); };
 if (Step>=1 && !Pawn) return;
 switch (Step)
 {
 case 0:
  if (!Pawn || Elapsed<1) return;
  Travel(TEXT("/Game/Crosshair/Maps/L_Grid")); Next(1); return;
 case 1:
 {
  ACrosshairCharacter* Other=Bot();
  if (!Mode || !MapName.Contains(TEXT("L_Grid")) || !Other || Elapsed<2) { if (Elapsed>120) Check(false,TEXT("Grid match loads")); return; }
  // The lone bot waits under the map so it cannot interrupt the movement checks.
  Other->GetCharacterMovement()->DisableMovement();
  Other->SetActorLocation(Other->GetActorLocation()-FVector(0,0,1000),false,nullptr,ETeleportType::TeleportPhysics);
  FHitResult Ground; FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairMoveSpot),false,Pawn);
  const FVector Spot(5000,-2000,0);
  if (!Check(World->LineTraceSingleByChannel(Ground,Spot+FVector(0,0,800),Spot-FVector(0,0,800),ECC_Pawn,Params),TEXT("Open ground for movement checks"))) return;
  MoveFloorZ=Ground.ImpactPoint.Z;
  Pawn->SetActorLocation(Ground.ImpactPoint+FVector(0,0,98),false,nullptr,ETeleportType::TeleportPhysics);
  PC->SetControlRotation(FRotator::ZeroRotator);
  Next(2); return;
 }
 case 2:
  if (Elapsed<.8) return;
  if (!Check(Half()==96.f && ShotHits(130.f,FVector::YAxisVector),TEXT("Standing soldier is hit at chest height"))) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO standing head height %.0f"),HeadHeight());
  Tap(EKeys::LeftControl); Next(3); return;
 case 3:
  if (Elapsed<.9) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO prone capsule %.0f head height %.0f"),Half(),HeadHeight());
  if (!Check(Current()==ECrosshairStance::Prone && Half()==CrosshairStanceRules::ProneHalfHeight,TEXT("Left Ctrl while walking lies down with a low capsule"))) return;
  if (!Check(HeadHeight()<60.f && !ShotHits(130.f,FVector::YAxisVector) && !ShotHits(90.f,FVector::YAxisVector),TEXT("Prone: shots at standing chest and waist height pass over the body"))) return;
  if (!Check(ShotHits(20.f,FVector::YAxisVector),TEXT("Prone: a shot along the floor still hits the body"))) return;
  Tap(EKeys::LeftControl); Next(4); return;
 case 4:
  if (Elapsed<.9) return;
  if (!Check(Current()==ECrosshairStance::Normal && !Pawn->bIsCrouched && Half()==96.f && ShotHits(130.f,FVector::YAxisVector),TEXT("Left Ctrl again stands back up with the full hit box"))) return;
  Key(EKeys::W,IE_Pressed); Key(EKeys::LeftShift,IE_Pressed); Next(5); return;
 case 5:
  if (Elapsed<.7) return;
  if (!Check(Pawn->GetSprintAlpha()==1.f && FMath::IsNearlyEqual(Pawn->GetCharacterMovement()->MaxWalkSpeed,Pawn->SprintSpeed*Pawn->GetWeaponMoveSpeedMultiplier(),.01f) && Pawn->IsSprinting(),TEXT("Holding sprint builds to full sprint speed"))) return;
  Tap(EKeys::LeftControl); Next(6); return;
 case 6:
  if (Elapsed<.3) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO dive speed %.0f rising %.0f capsule %.0f"),Pawn->GetVelocity().Size2D(),Pawn->GetVelocity().Z,Half());
  if (!Check(Current()==ECrosshairStance::Dive && Pawn->GetCharacterMovement()->IsFalling() && Pawn->GetVelocity().Size2D()>=700.f && Half()==CrosshairStanceRules::DiveHalfHeight,TEXT("Left Ctrl while sprinting dives forward"))) return;
  { const FVector Forward=Pawn->GetActorForwardVector(); const FVector Pelvis=Pawn->GetMesh()->GetBoneLocation(TEXT("pelvis")),Head=Pawn->GetMesh()->GetBoneLocation(TEXT("head")); if (!Check(FVector::DotProduct(Head-Pelvis,Forward)>30.f,TEXT("The dive goes head first"))) return; }
  Next(7); return;
 case 7:
  if (Current()==ECrosshairStance::Dive) { if (Elapsed>5) Check(false,TEXT("Dive lands")); return; }
  if (Elapsed<.3) return;
  if (!Check(Current()==ECrosshairStance::Prone && Half()==CrosshairStanceRules::ProneHalfHeight,TEXT("A dive lands prone"))) return;
  // Back to the open ground: the run so far has carried the soldier to the far buildings.
  Pawn->SetActorLocation(FVector(5000,-2000,Pawn->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
  Pawn->SetActorLocation(FVector(5000,-2000,MoveFloorZ+40),false,nullptr,ETeleportType::TeleportPhysics);
  Tap(EKeys::LeftControl); Next(8); return;
 case 8:
  if (Elapsed<1.0) return;
  if (!Check(Current()==ECrosshairStance::Normal && Pawn->IsSprinting(),TEXT("Standing from a dive with sprint held runs again"))) return;
  Tap(EKeys::C); Next(9); return;
 case 9:
  if (Elapsed<.1) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO slide speed %.0f capsule %.0f"),Pawn->GetVelocity().Size2D(),Half());
  if (!Check(Current()==ECrosshairStance::Slide && Half()==CrosshairStanceRules::SlideHalfHeight && Pawn->GetVelocity().Size2D()>=650.f,TEXT("Crouch while sprinting slides forward with a low capsule"))) return;
  Next(10); return;
 case 10:
 {
  // Mid-slide the body leans back: shots at standing chest height go over it.
  if (Elapsed>=.3 && Elapsed<.6 && !bSawSlidePose)
  {
   bSawSlidePose=true;
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO slide head height %.0f"),HeadHeight());
   if (!Check(HeadHeight()<115.f && !ShotHits(130.f,FVector::YAxisVector),TEXT("Slide: the body is low enough that chest-height shots pass over"))) return;
   { const FVector Forward=Pawn->GetActorForwardVector(); const FVector Pelvis=Pawn->GetMesh()->GetBoneLocation(TEXT("pelvis")),Foot=Pawn->GetMesh()->GetBoneLocation(TEXT("foot_r")),Head=Pawn->GetMesh()->GetBoneLocation(TEXT("head")); if (!Check(FVector::DotProduct(Foot-Pelvis,Forward)>40.f && FVector::DotProduct(Head-Pelvis,Forward)<0.f,TEXT("The slide goes feet first, leaning back"))) return; }
  }
  if (Current()==ECrosshairStance::Slide) { if (Elapsed>4) Check(false,TEXT("Slide ends")); return; }
  if (Pawn->bIsCrouched) { if (Elapsed>6) Check(false,TEXT("A slide pops back up to standing")); return; }
  if (!Check(bSawSlidePose && Current()==ECrosshairStance::Normal && Half()==96.f,TEXT("A slide pops back up to standing"))) return;
  Key(EKeys::W,IE_Released); Next(11); return;
 }
 case 11:
  if (Elapsed<.5) return;
  if (!Check(!Pawn->bIsCrouched,TEXT("Still standing after the slide"))) return;
  Key(EKeys::S,IE_Pressed); Next(12); return;
 case 12:
  if (Elapsed<.5) return;
  if (!Check(Pawn->GetSprintAlpha()==0.f && FMath::IsNearlyEqual(Pawn->GetCharacterMovement()->MaxWalkSpeed,Pawn->WalkSpeed*Pawn->GetWeaponMoveSpeedMultiplier(),.01f),TEXT("Sprint held while backing up does not sprint"))) return;
  Key(EKeys::S,IE_Released); Key(EKeys::LeftShift,IE_Released); Next(13); return;
 case 13:
  if (Elapsed<.4) return;
  Tap(EKeys::C); Next(14); return;
 case 14:
  if (Elapsed<.3) return;
  if (!Check(Pawn->bIsCrouched && Current()==ECrosshairStance::Normal,TEXT("Crouch without sprinting is a plain crouch, not a slide"))) return;
  Tap(EKeys::LeftControl); Next(15); return;
 case 15:
  if (Elapsed<.4) return;
  if (!Check(Current()==ECrosshairStance::Prone,TEXT("Left Ctrl from a crouch lies down"))) return;
  Tap(EKeys::C); Next(16); return;
 case 16:
  if (Elapsed<.4) return;
  if (!Check(Current()==ECrosshairStance::Normal && Pawn->bIsCrouched && Half()==CrosshairStanceRules::CrouchHalfHeight,TEXT("Crouch from prone comes up to a crouch"))) return;
  Tap(EKeys::C); StairMap=0; Next(17); return;
 case 17:
  if (Elapsed<.5) return;
  Travel(StairMap==0 ? TEXT("/Game/Crosshair/Maps/L_Nuketown") : TEXT("/Game/Crosshair/Maps/L_Grid")); Next(18); return;
 case 18:
 {
  const TCHAR* Wanted=StairMap==0 ? TEXT("L_Nuketown") : TEXT("L_Grid");
  ACrosshairCharacter* Soldier=Bot();
  const ACrosshairStairLinks* Stairs=Mode ? Mode->GetStairLinks() : nullptr;
  if (!MapName.Contains(Wanted) || !Soldier || !Stairs) { if (Elapsed>150) Check(false,TEXT("Match stair links are built")); return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO %s stair links %d"),Wanted,Stairs->GetLinks().Num());
  for (const ACrosshairStairLinks::FLink& Link:Stairs->GetLinks()) UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO %s flight %s to %s"),Wanted,*Link.Lower.ToCompactString(),*Link.Upper.ToCompactString());
  if (StairMap==0 && !Check(Stairs->GetLinks().Num()>=2,TEXT("Nuketown has staircases for both houses"))) return;
  if (StairMap==0)
  {
   TArray<FVector> Trip;
   if (!Check(Stairs->PickTrip(Soldier->GetActorLocation(),Trip) && Trip.Num()>=2,TEXT("A bot on the ground can start a staircase trip"))) return;
  }
  // The player waits under the map; the bot climbs the tallest flight, whose links have registered by now.
  Pawn->GetCharacterMovement()->DisableMovement();
  Pawn->SetActorLocation(FVector(Pawn->GetActorLocation().X,Pawn->GetActorLocation().Y,-1000),false,nullptr,ETeleportType::TeleportPhysics);
  const ACrosshairStairLinks::FLink* Best=nullptr;
  for (const ACrosshairStairLinks::FLink& Link:Stairs->GetLinks()) if (!Best || Link.Upper.Z-Link.Lower.Z>Best->Upper.Z-Best->Lower.Z) Best=&Link;
  if (Best) { StairLower=Best->Lower; StairUpper=Best->Upper; StairRoute=Best->Route; }
  else
  {
   // Where the navmesh already covers the climb, the bot only needs to choose to go up.
   StairLower=Soldier->GetActorLocation()-FVector(0,0,97);
   bool bPicked=false;
   for (int32 Try=0;Try<8 && !bPicked;++Try) bPicked=Stairs->PickUpperGoal(Soldier->GetActorLocation(),StairUpper);
   if (!Check(bPicked,TEXT("Grid: the navmesh reaches an upper level bots can pick"))) return;
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MOVEMENT_OK")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
  }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO %s climbing %s to %s"),Wanted,*StairLower.ToCompactString(),*StairUpper.ToCompactString());
  Next(19); return;
 }
 case 19:
 {
  if (Elapsed<1) return;
  ACrosshairCharacter* Soldier=Bot();
  Soldier->SetActorLocation(StairLower+FVector(0,0,110),false,nullptr,ETeleportType::TeleportPhysics);
  auto* Brain=Cast<ACrosshairBotController>(Soldier->GetController());
  Brain->bPassive=true; Brain->Target=nullptr;
  Brain->StartStairTrip(StairRoute);
  Next(20); return;
 }
 case 20:
 {
  ACrosshairCharacter* Soldier=Bot();
  if (Soldier && Soldier->GetActorLocation().Z>=StairUpper.Z+40.f)
  {
   if (!Check(true,TEXT("A bot walks up the staircase"))) return;
   auto* Brain=Cast<ACrosshairBotController>(Soldier->GetController());
   Algo::Reverse(StairRoute);
   Brain->StartStairTrip(StairRoute);
   Next(21); return;
  }
  if (Elapsed>70) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO bot stuck at %s"),Soldier ? *Soldier->GetActorLocation().ToCompactString() : TEXT("none")); Check(false,TEXT("A bot walks up the staircase")); }
  return;
 }
 case 21:
 {
  ACrosshairCharacter* Soldier=Bot();
  if (Soldier && Soldier->GetActorLocation().Z<=StairLower.Z+135.f)
  {
   if (!Check(true,TEXT("A bot walks back down the staircase"))) return;
   ++StairMap; Next(17); return;
  }
  if (Elapsed>70) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO bot stuck at %s"),Soldier ? *Soldier->GetActorLocation().ToCompactString() : TEXT("none")); Check(false,TEXT("A bot walks back down the staircase")); }
  return;
 }
 default: return;
 }
}
void UCrosshairMatchTest::TickOnline()
{
 UWorld* World=GetWorld();
 auto* Session=GetGameInstance()->GetSubsystem<UCrosshairMatchSession>();
 auto* PC=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
 const auto* Match=ACrosshairMatchState::Get(World);
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 const FString CodeFile=FPaths::ProjectSavedDir()/TEXT("CrosshairOnlineCode.txt");
 // The joined player writes this once it has played on the host; the host stays up until then.
 const FString ClientDoneFile=FPaths::ProjectSavedDir()/TEXT("CrosshairOnlineClientDone.txt");
 // The removed player writes this once its rejoin was refused.
 const FString ClientRemovedFile=FPaths::ProjectSavedDir()/TEXT("CrosshairOnlineClientRemoved.txt");
 if (Session->LanStatus!=OnlineLastStatus) { OnlineLastStatus=Session->LanStatus; UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ONLINE_INFO status: %s"),*OnlineLastStatus); }
 auto Finish=[&]{ UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ONLINE_DONE")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); };
 const bool bHost=HasMatchTestFlag(TEXT("CrosshairOnlineHost"));
 // A soldier played from the other machine (not a bot, not this machine's own).
 auto Remote=[&]()->ACrosshairCharacter*
 {
  for (TActorIterator<ACrosshairCharacter> It(World);It;++It) if (!It->IsBot() && !It->IsLocallyControlled() && !It->Health->bDead) return *It;
  return nullptr;
 };
 switch (Step)
 {
 case 0:
  if (!PC || !PC->GetPawn() || Elapsed<3) return;
  if (!Check(UCrosshairMatchSession::IsOnlineConfigured(),TEXT("The Epic IDs are read from the local file"))) return;
  if (bHost) { IFileManager::Get().Delete(*CodeFile); IFileManager::Get().Delete(*ClientDoneFile); IFileManager::Get().Delete(*ClientRemovedFile); Session->HostOnlineMatch(); Next(1); }
  else Next(2);
  return;
 case 1:
  if (!Match || !Match->bInLobby || Match->JoinCode.IsEmpty()) { if (Elapsed>90) Check(false,TEXT("Host signs in with Epic and opens a lobby with a code")); return; }
  if (!Check(CrosshairOnlineCode::IsValid(Match->JoinCode) && World->GetNetMode()==NM_ListenServer,TEXT("Host signs in with Epic and opens a lobby with a code"))) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ONLINE_INFO hosting with code %s"),*Match->JoinCode);
  FFileHelper::SaveStringToFile(Match->JoinCode,*CodeFile);
  Next(3); return;
 case 3:
  if (!Match || Match->CountHumans()<2) { if (Elapsed>120) Check(false,TEXT("A second player joins through the code")); return; }
  if (Elapsed<1) return;
  Check(true,TEXT("A second player joins through the code"));
  // The client tried a wrong code first; the host turned it away before letting the right one in.
  if (!Check(Session->JoinGate.Failures.Num()==1 && Session->JoinGate.Failures.CreateConstIterator().Value()==1,TEXT("The host refused a join with the wrong code"))) return;
  // Give the joined player a moment in the lobby, then start like the host would (Start match).
  StepStarted=FPlatformTime::Seconds(); Next(5); return;
 case 5:
  if (Elapsed<4) return;
  if (!Check(PC && PC->bLobbyScreen && PC->GetVisibleMenuRows().Contains(PC->LobbyStartRow),TEXT("The Online host's lobby shows Start match"))) return;
  PC->ActivateMenuRow(PC->LobbyStartRow);
  Next(6); return;
 case 6:
  if (!Match || Match->bInLobby || !PC->GetPawn() || !Remote()) { if (Elapsed>40) Check(false,TEXT("The Online match starts and the host sees the joined player's soldier")); return; }
  Check(true,TEXT("The Online match starts and the host sees the joined player's soldier"));
  Next(8); return;
 case 8:
  if (!IFileManager::Get().FileExists(*ClientDoneFile)) { if (Elapsed>90) Check(false,TEXT("The joined player confirms the Online match")); return; }
  Check(true,TEXT("The joined player confirms the Online match"));
  {
   // The host removes the joined player, who then cannot rejoin with the code.
   APlayerController* Joined=nullptr;
   for (FConstPlayerControllerIterator It=World->GetPlayerControllerIterator();It;++It) if (It->Get() && !It->Get()->IsLocalController()) Joined=It->Get();
   if (!Check(Joined && Session->RemovePlayer(Joined),TEXT("The host removes the joined player"))) return;
  }
  Next(12); return;
 case 12:
  if (!IFileManager::Get().FileExists(*ClientRemovedFile) || (Match && Match->CountHumans()>1)) { if (Elapsed>120) Check(false,TEXT("The removed player is refused when rejoining with the code")); return; }
  if (!Check(Session->JoinGate.Removed.Num()==1,TEXT("The removed player is refused when rejoining with the code"))) return;
  // Leaving removes the code listing.
  Session->LeaveMatch();
  Next(10); return;
 case 10:
  if (Elapsed<4) return;
  if (!Check(!Session->HasLanSession() && Session->OnlineCode.IsEmpty(),TEXT("Leaving ends the Online match and its code"))) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ONLINE_HOST_OK"));
  Finish(); return;
 case 2:
 {
  FString Code;
  if (!FFileHelper::LoadFileToString(Code,*CodeFile)) { if (Elapsed>120) Check(false,TEXT("The host published a code")); return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ONLINE_INFO joining with code %s"),*Code);
  OnlineJoinCode=Code;
  // First with a wrong code: the host must turn the player away.
  Session->TestSentCode=TEXT("WRONG2");
  Session->JoinOnlineMatch(Code); Next(11); return;
 }
 case 11:
  if (Session->LanStatus!=TEXT("Wrong match code.") || World->GetNetMode()==NM_Client || !PC || !PC->GetPawn()) { if (Elapsed>90) Check(false,TEXT("The host refuses a wrong code and the player is told why")); return; }
  Check(true,TEXT("The host refuses a wrong code and the player is told why"));
  Session->TestSentCode.Reset();
  Next(14); return;
 case 14:
  // Retry like a player would, after a few seconds: Epic's peer-to-peer link needs a moment to close on both sides.
  if (Elapsed<10) return;
  Session->JoinOnlineMatch(OnlineJoinCode); Next(4); return;
 case 4:
  if (!Match || World->GetNetMode()!=NM_Client || !Match->bInLobby) { if (Elapsed>90) Check(false,TEXT("The joined player reaches the host's lobby through Epic")); return; }
  // Replicated state arrives over a few frames after the map loads.
  if ((Match->JoinCode.IsEmpty() || Match->CountHumans()<2) && Elapsed<20) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ONLINE_INFO client lobby: code '%s' (joined with '%s'), humans %d, pawn %d"),*Match->JoinCode,*OnlineJoinCode,Match->CountHumans(),PC && PC->GetPawn() ? 1 : 0);
  if (!Check(Match->JoinCode==OnlineJoinCode && Match->CountHumans()>=2 && !PC->GetPawn(),TEXT("The joined player reaches the host's lobby through Epic and sees its code"))) return;
  Next(7); return;
 case 7:
 {
  if (!Match || Match->bInLobby || !PC || !PC->GetPawn() || !Remote()) { if (Elapsed>90) Check(false,TEXT("The joined player spawns when the host starts and sees the host's soldier")); return; }
  if (!Check(World->GetNetMode()==NM_Client,TEXT("The joined player spawns when the host starts and sees the host's soldier"))) return;
  FFileHelper::SaveStringToFile(TEXT("ok"),*ClientDoneFile);
  Next(9); return;
 }
 case 9:
  // The host removes this player: back in practice, told why.
  if (World->GetNetMode()==NM_Client || !PC || !PC->GetPawn()) { if (Elapsed>60) Check(false,TEXT("The removed player returns to practice and is told why")); return; }
  if (!Check(Session->LanStatus==TEXT("The host removed you from this match."),TEXT("The removed player returns to practice and is told why"))) return;
  Session->LanStatus.Reset();
  Session->JoinOnlineMatch(OnlineJoinCode); Next(13); return;
 case 13:
  if (Session->LanStatus!=TEXT("The host removed you from this match.") || World->GetNetMode()==NM_Client || !PC || !PC->GetPawn()) { if (Elapsed>90) Check(false,TEXT("A removed player cannot rejoin with the code")); return; }
  Check(true,TEXT("A removed player cannot rejoin with the code"));
  FFileHelper::SaveStringToFile(TEXT("ok"),*ClientRemovedFile);
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ONLINE_CLIENT_OK"));
  Finish(); return;
 default: return;
 }
}
void UCrosshairMatchTest::TickMenuVisual()
{
 auto* PC=Cast<ACrosshairPlayerController>(GetWorld()->GetFirstPlayerController());
 if (!PC || !PC->GetPawn()) return;
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 auto Key=[&](FKey K){ PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Pressed,1.f)); };
 static const TCHAR* Names[]={TEXT("1_Home"),TEXT("2_ExitPopup"),TEXT("3_Play"),TEXT("4_Customize"),TEXT("5_Settings"),TEXT("6_Paused")};
 // Odd steps photograph what the even step before them set up.
 if (Step%2==1)
 {
  if (Elapsed<1.0) return;
  FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Screenshots")/FString::Printf(TEXT("Menu_%s.png"),Names[Step/2]),false,false);
  Next(Step+1); return;
 }
 if (Elapsed<(Step==0 ? 3.0 : 1.0)) return;
 switch (Step/2)
 {
 case 0: PC->ShowHome(); break;
 case 1: Key(EKeys::Escape); break;
 case 2: Key(EKeys::Escape); PC->ActivateMenuRow(PC->HubPlayRow); PC->SetMenuTab(8); break;
 case 3: Key(EKeys::Escape); PC->ActivateMenuRow(PC->HubCustomizeRow); break;
 case 4: Key(EKeys::Escape); PC->ActivateMenuRow(PC->HubSettingsRow); PC->SetMenuTab(2); break;
 case 5: Key(EKeys::Escape); PC->bFromHome=false; PC->ToggleMenu(); Key(EKeys::Escape); break;
 default: UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MENU_VISUAL_OK")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
 }
 Next(Step+1);
}
void UCrosshairMatchTest::TickMovementVisual()
{
 UWorld* World=GetWorld();
 auto* Replay=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>();
 auto* PC=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
 auto* Pawn=PC ? Cast<ACrosshairCharacter>(PC->GetPawn()) : nullptr;
 const auto* Mode=World->GetAuthGameMode<ACrosshairMatchGameMode>();
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 const double Seen=World->GetTimeSeconds()-WorldMark;
 auto Key=[&](FKey K,EInputEvent Event){ PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Released ? 0.f : 1.f)); };
 auto Tap=[&](FKey K){ Key(K,IE_Pressed); Key(K,IE_Released); };
 auto Advance=[&](int32 NewStep){ Next(NewStep); WorldMark=World->GetTimeSeconds(); VisualShot=0; };
 // Takes the next named shot once its moment in the current step has arrived; true when none remain.
 auto Shots=[&](std::initializer_list<TPair<double,const TCHAR*>> List)
 {
  const TArray<TPair<double,const TCHAR*>> Wanted(List);
  if (Wanted.IsValidIndex(VisualShot) && Seen>=Wanted[VisualShot].Key)
  {
   FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Screenshots")/FString::Printf(TEXT("Move_%s.png"),Wanted[VisualShot].Value),false,false);
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO shot %s stance=%d speed=%.0f"),Wanted[VisualShot].Value,int32(Pawn->Stance->GetStance()),Pawn->GetVelocity().Size2D());
   ++VisualShot;
  }
  return VisualShot>=Wanted.Num();
 };
 if (Step>=2 && (!Pawn || !VisualCamera.IsValid())) return;
 if (Step>=2)
 {
  // Side-on for the dive and crawl; ahead and to the side to see the slide's legs come at the camera.
  const FVector Forward=Pawn->GetActorForwardVector(),Right=Pawn->GetActorRightVector();
  const FVector Offset=Step>=7 ? Forward*240.f+Right*170.f+FVector(0,0,-5) : Right*260.f+FVector(0,0,10);
  const FVector At=Pawn->GetActorLocation();
  VisualCamera->SetActorLocationAndRotation(At+Offset,(At-FVector(0,0,20)-(At+Offset)).Rotation());
 }
 switch (Step)
 {
 case 0:
 {
  if (!Pawn || Elapsed<1) return;
  FCrosshairBotMatchOptions Options; Options.BotCount=1;
  Replay->ChangePracticeMap(TEXT("/Game/Crosshair/Maps/L_Grid"),UCrosshairMatchSession::TravelOptions(Options,false));
  Next(1); return;
 }
 case 1:
 {
  ACrosshairCharacter* Other=nullptr;
  for (TActorIterator<ACrosshairCharacter> It(World);It;++It) if (It->IsBot()) Other=*It;
  if (!Pawn || !Mode || !World->GetMapName().Contains(TEXT("L_Grid")) || !Other || Elapsed<4) { if (Elapsed>150) Check(false,TEXT("Grid match loads")); return; }
  Other->GetCharacterMovement()->DisableMovement();
  Other->SetActorLocation(Other->GetActorLocation()-FVector(0,0,1000),false,nullptr,ETeleportType::TeleportPhysics);
  FHitResult Ground; FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairVisualSpot),false,Pawn);
  // Film on open, level, sunlit ground: clear for the whole run ahead, and to the side for the camera.
  bool bFound=false;
  for (double X=-5000;X<=5000 && !bFound;X+=400)
   for (double Y=-8500;Y<=3500 && !bFound;Y+=400)
   {
    const FVector Column(X,Y,0);
    if (!World->LineTraceSingleByChannel(Ground,Column+FVector(0,0,3000),Column-FVector(0,0,800),ECC_Pawn,Params) || Ground.ImpactNormal.Z<.98f) continue;
    const FVector Chest=Ground.ImpactPoint+FVector(0,0,120);
    const FCollisionShape Probe=FCollisionShape::MakeSphere(90.f);
    FHitResult Blocked;
    bFound=!World->SweepSingleByChannel(Blocked,Chest-FVector(200,0,0),Chest+FVector(2800,0,0),FQuat::Identity,ECC_Pawn,Probe,Params)
     && !World->SweepSingleByChannel(Blocked,Chest+FVector(1300,-700,0),Chest+FVector(1300,700,0),FQuat::Identity,ECC_Pawn,Probe,Params)
     && !World->SweepSingleByChannel(Blocked,Chest,Chest+FVector(0,700,0),FQuat::Identity,ECC_Pawn,Probe,Params);
    if (bFound) VisualSpot=Ground.ImpactPoint;
   }
  if (!Check(bFound,TEXT("Open ground for the film"))) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO filming at %s"),*VisualSpot.ToCompactString());
  Pawn->SetActorLocation(VisualSpot+FVector(0,0,98),false,nullptr,ETeleportType::TeleportPhysics);
  PC->SetControlRotation(FRotator::ZeroRotator);
  Pawn->bForceWorldBody=true; Pawn->GetMesh()->SetOwnerNoSee(false);
  VisualCamera=World->SpawnActor<ACameraActor>(Pawn->GetActorLocation(),FRotator::ZeroRotator);
  PC->SetViewTarget(VisualCamera.Get());
  World->GetWorldSettings()->SetTimeDilation(.3f);
  Advance(2); return;
 }
 case 2:
  if (Seen<.5) return;
  if (Shots({{.5,TEXT("0_Stand")}})) { Key(EKeys::W,IE_Pressed); Key(EKeys::LeftShift,IE_Pressed); Advance(3); }
  return;
 case 3:
  if (Seen<.8) return;
  Tap(EKeys::LeftControl); Advance(4); return;
 case 4:
  Shots({{.08,TEXT("1_DiveLaunch")},{.25,TEXT("2_DiveFlight")},{.5,TEXT("3_DiveFall")}});
  if (Pawn->Stance->GetStance()==ECrosshairStance::Prone && VisualShot>=3) Advance(5);
  else if (Seen>4) Check(false,TEXT("Dive lands for the film"));
  return;
 case 5:
  if (Shots({{.12,TEXT("4_Landing")},{.35,TEXT("5_LandedCrawl")},{.9,TEXT("6_CrawlA")},{1.3,TEXT("7_CrawlB")},{1.7,TEXT("8_CrawlC")}}) && Seen>1.9) { Tap(EKeys::LeftControl); Advance(6); }
  return;
 case 6:
  if (Seen<1.2) return;
  if (VisualShot==0) { VisualShot=1; Pawn->SetActorLocation(VisualSpot+FVector(0,0,98),false,nullptr,ETeleportType::TeleportPhysics); }
  if (Pawn->IsSprinting() && Seen>1.8) { Tap(EKeys::C); Advance(7); }
  else if (Seen>6) Check(false,TEXT("Sprinting again for the slide"));
  return;
 case 7:
  Shots({{.1,TEXT("9_SlideDrop")},{.35,TEXT("A_Slide")},{.6,TEXT("B_SlideLate")}});
  if (Pawn->Stance->GetStance()==ECrosshairStance::Normal && VisualShot>=3) Advance(8);
  return;
 case 8:
  if (Shots({{.05,TEXT("C_PopUp")},{.3,TEXT("D_Standing")}}) && Seen>.6) Advance(9);
  return;
 case 9:
  if (Elapsed<3) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MOVEMENT_VISUAL_OK")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
 default: return;
 }
}
void UCrosshairMatchTest::TickNavProbe()
{
 UWorld* World=GetWorld();
 auto* Replay=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>();
 static const TArray<TPair<const TCHAR*,const TCHAR*>> Maps={{TEXT("Nuketown"),TEXT("/Game/Crosshair/Maps/L_Nuketown")},{TEXT("Grid"),TEXT("/Game/Crosshair/Maps/L_Grid")},{TEXT("SpaceStation"),TEXT("/Game/Crosshair/Maps/L_SpaceStation")}};
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 const APawn* Pawn=World->GetFirstPlayerController() ? World->GetFirstPlayerController()->GetPawn() : nullptr;
 const int32 Index=Step/2;
 if (Index>=Maps.Num()) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_NAV_OK")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return; }
 if (Step%2==0)
 {
  if (!Pawn || Elapsed<1) return;
  FCrosshairBotMatchOptions Options; Options.BotCount=1;
  Replay->ChangePracticeMap(Maps[Index].Value,UCrosshairMatchSession::TravelOptions(Options,false));
  Next(Step+1); return;
 }
 const auto* Mode=World->GetAuthGameMode<ACrosshairMatchGameMode>();
 auto* Navigation=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
 if (!Pawn || !Mode || !World->GetMapName().Contains(FPaths::GetBaseFilename(Maps[Index].Value)) || Elapsed<8 || !Navigation || Navigation->IsNavigationBuildInProgress()) return;
 ProbeNavFloors(Maps[Index].Key);
 Next(Step+1);
}

// Two-process same-network test: one instance runs -CrosshairLanHost, a second -CrosshairLanClient.
// Read-only body measurement for fitting soldier gear (-CrosshairSmoke -CrosshairSoldierProbe).
// Logs, per body region, mesh-space surface extents by height using each vertex's dominant bone.
void UCrosshairMatchTest::ProbeSoldier()
{
#if WITH_EDITORONLY_DATA
 const USkeletalMesh* Body=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Crosshair/Soldiers/SKM_PracticeSoldier.SKM_PracticeSoldier"));
 const FSkeletalMeshModel* Model=Body ? Body->GetImportedModel() : nullptr;
 if (!Check(Model && Model->LODModels.Num()>0,TEXT("Soldier body mesh model available"))) return;
 const FReferenceSkeleton& Ref=Body->GetRefSkeleton();
 TArray<FTransform> Global; Global.SetNum(Ref.GetNum());
 for (int32 i=0;i<Ref.GetNum();++i) { const int32 Parent=Ref.GetParentIndex(i); Global[i]=Parent==INDEX_NONE ? Ref.GetRefBonePose()[i] : Ref.GetRefBonePose()[i]*Global[Parent]; }
 for (const TCHAR* Name:{TEXT("pelvis"),TEXT("spine_01"),TEXT("spine_02"),TEXT("spine_03"),TEXT("neck_01"),TEXT("head"),TEXT("clavicle_l"),TEXT("upperarm_l"),TEXT("lowerarm_l"),TEXT("hand_l"),TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l")})
 {
  const int32 Index=Ref.FindBoneIndex(Name);
  if (Index!=INDEX_NONE) UE_LOG(LogTemp,Display,TEXT("SOLDIER_BONE %s pos=%s xaxis=%s"),Name,*Global[Index].GetLocation().ToCompactString(),*Global[Index].GetUnitAxis(EAxis::X).ToCompactString());
 }
 struct FRegion { const TCHAR* Name; TArray<FName> Bones; TMap<int32,FBox> Slices; FBox All=FBox(ForceInit); };
 TArray<FRegion> Regions={
  {TEXT("torso"),{TEXT("spine_02"),TEXT("spine_03"),TEXT("spine_04"),TEXT("spine_05")}},
  {TEXT("belly"),{TEXT("pelvis"),TEXT("spine_01")}},
  {TEXT("head"),{TEXT("head")}},
  {TEXT("neck"),{TEXT("neck_01"),TEXT("neck_02")}},
  {TEXT("thigh_l"),{TEXT("thigh_l")}},
  {TEXT("calf_l"),{TEXT("calf_l")}},
  {TEXT("upperarm_l"),{TEXT("upperarm_l")}}};
 const FSkeletalMeshLODModel& Lod=Model->LODModels[0];
 for (const FSkelMeshSection& Section:Lod.Sections)
  for (const FSoftSkinVertex& Vertex:Section.SoftVertices)
  {
   int32 Best=0; for (int32 k=1;k<MAX_TOTAL_INFLUENCES;++k) if (Vertex.InfluenceWeights[k]>Vertex.InfluenceWeights[Best]) Best=k;
   const int32 BoneIndex=Section.BoneMap.IsValidIndex(Vertex.InfluenceBones[Best]) ? Section.BoneMap[Vertex.InfluenceBones[Best]] : INDEX_NONE;
   if (BoneIndex==INDEX_NONE) continue;
   const FName Bone=Ref.GetBoneName(BoneIndex);
   const FVector P=FVector(Vertex.Position);
   for (FRegion& Region:Regions) if (Region.Bones.Contains(Bone)) { Region.All+=P; Region.Slices.FindOrAdd(FMath::FloorToInt(P.Z/4.f))+=P; }
  }
 for (FRegion& Region:Regions)
 {
  UE_LOG(LogTemp,Display,TEXT("SOLDIER_REGION %s all min=%s max=%s"),Region.Name,*Region.All.Min.ToCompactString(),*Region.All.Max.ToCompactString());
  Region.Slices.KeySort([](int32 A,int32 B){ return A<B; });
  for (const TPair<int32,FBox>& Slice:Region.Slices)
   UE_LOG(LogTemp,Display,TEXT("SOLDIER_SLICE %s z=%d x=[%.1f,%.1f] y=[%.1f,%.1f]"),Region.Name,Slice.Key*4,Slice.Value.Min.X,Slice.Value.Max.X,Slice.Value.Min.Y,Slice.Value.Max.Y);
 }
 UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_SOLDIER_PROBE_OK"));
#endif
 bDone=true; FPlatformMisc::RequestExitWithStatus(false,0);
}
// Graphics check (-CrosshairSmoke -CrosshairGraphicsCheck): the shared lighting rig is applied on
// every built-in map and on a freshly imported user map, with a screenshot of each.
void UCrosshairMatchTest::TickGraphics()
{
 UWorld* World=GetWorld();
 auto* Library=GetGameInstance()->GetSubsystem<UCrosshairMapLibrary>();
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 const FString MapName=World->GetMapName();
 APlayerController* PC=World->GetFirstPlayerController();
 if (FPlatformTime::Seconds()-Started>600) { Check(false,TEXT("Graphics check timeout")); return; }
 auto Capture=[&](const TCHAR* Name){ FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Screenshots")/Name,false,false); };
 auto CheckRig=[&](const TCHAR* Map)->bool
 {
  const auto* Environment=World->GetSubsystem<UCrosshairEnvironmentSubsystem>();
  int32 Suns=0,Skies=0,Fogs=0,Clouds=0,Grades=0;
  for (TActorIterator<ADirectionalLight> It(World);It;++It) if (const auto* Light=Cast<UDirectionalLightComponent>(It->GetLightComponent()); Light && Light->IsUsedAsAtmosphereSunLight()) ++Suns;
  for (TActorIterator<ASkyLight> It(World);It;++It) if (It->GetLightComponent() && It->GetLightComponent()->bRealTimeCapture) ++Skies;
  for (TActorIterator<AExponentialHeightFog> It(World);It;++It) if (It->GetComponent() && It->GetComponent()->bEnableVolumetricFog) ++Fogs;
  for (TActorIterator<AVolumetricCloud> It(World);It;++It) ++Clouds;
  for (TActorIterator<APostProcessVolume> It(World);It;++It) if (It->ActorHasTag(UCrosshairEnvironmentSubsystem::EnvironmentTag) && It->bUnbound) ++Grades;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO %s suns=%d realtimeSky=%d volumetricFog=%d clouds=%d grade=%d"),Map,Suns,Skies,Fogs,Clouds,Grades);
  if (Environment) UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO %s sky=%s"),Map,Environment->Profile.Name);
  return Check(Environment && Environment->IsApplied() && Suns==1 && Skies>=1 && Fogs>=1 && Clouds>=1 && Grades==1,
   *FString::Printf(TEXT("%s gets the shared realistic lighting rig"),Map));
 };
 auto ProbeArms=[&](const TCHAR* Map)
 {
  auto* Hero=PC ? Cast<ACrosshairCharacter>(PC->GetPawn()) : nullptr;
  if (!Hero) return;
  USkeletalMeshComponent* Arms=Hero->GetFirstPersonMesh();
  const FTransform Eye=Hero->GetFirstPersonCameraComponent()->GetComponentTransform();
  auto Local=[&](const FVector& W){ return Eye.InverseTransformPosition(W).ToString(); };
  const auto* View=Cast<UCrosshairViewmodelAnimInstance>(Arms->GetAnimInstance());
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ARMS %s ik=%d shoulder=%s elbow=%s hand=%s goal=%s"),Map,View ? View->bLeftHandIK : -1,
   *Local(Arms->GetBoneLocation(TEXT("upperarm_l"))),*Local(Arms->GetBoneLocation(TEXT("lowerarm_l"))),*Local(Arms->GetBoneLocation(TEXT("hand_l"))),
   View ? *Local(Arms->GetComponentTransform().TransformPosition(View->LeftHandTarget)) : TEXT("-"));
  if (auto* Weapon=Hero->Inventory->GetPresentationWeapon())
  {
   const FBox Box=Weapon->PresentationMesh->Bounds.GetBox();
   const FTransform M=Weapon->PresentationMesh->GetComponentTransform();
   const FBox LocalBox=Weapon->PresentationMesh->GetStaticMesh() ? Weapon->PresentationMesh->GetStaticMesh()->GetBoundingBox() : FBox(ForceInit);
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_ARMS weapon local=%s origin=%s +X=%s +Z=%s worldbox=%s..%s"),*LocalBox.ToString(),*Local(M.GetLocation()),
    *Eye.InverseTransformVector(M.TransformVector(FVector::XAxisVector)).ToString(),*Eye.InverseTransformVector(M.TransformVector(FVector::ZAxisVector)).ToString(),*Local(Box.Min),*Local(Box.Max));
  }
 };
 auto Look=[&](float Pitch){ if (PC) { FRotator View=PC->GetControlRotation(); View.Pitch=Pitch; PC->SetControlRotation(View); } };
 const bool bReady=PC && PC->GetPawn();
 switch (Step)
 {
 case 0:
  if (!bReady || !MapName.Contains(TEXT("L_Practice")) || Elapsed<6) return;
  if (!CheckRig(TEXT("Testing Map"))) return;
  Look(-4); Capture(TEXT("GfxPractice.png")); Next(40); return;
 case 40:
 {
  if (Elapsed<1.5) return;
  // Front close-up of three soldiers (different designs) to check that chest plates sit below the chin.
  auto* Hero=PC ? Cast<ACrosshairCharacter>(PC->GetPawn()) : nullptr;
  if (!Hero) return;
  // Stand 2.2 m in front of the nearest practice soldier, facing it (targets face the player).
  ACrosshairDummy* Soldier=nullptr; float Best=FLT_MAX;
  for (TActorIterator<ACrosshairDummy> It(World);It;++It) if (const float D=FVector::Dist(It->GetActorLocation(),Hero->GetActorLocation()); D<Best) { Best=D; Soldier=*It; }
  if (!Check(Soldier!=nullptr,TEXT("A practice soldier exists for the front close-up"))) return;
  const FVector Front=Soldier->GetActorForwardVector().GetSafeNormal2D();
  Hero->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
  Hero->SetActorLocation(Soldier->GetActorLocation()+Front*220.f+FVector(0,0,-20),false,nullptr,ETeleportType::TeleportPhysics);
  PC->SetControlRotation((Soldier->GetActorLocation()+FVector(0,0,40)-Hero->GetFirstPersonCameraComponent()->GetComponentLocation()).Rotation());
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO front close-up of %s"),*Soldier->GetName());
  Next(41); return;
 }
 case 41:
  if (Elapsed<2.5) return;
  Capture(TEXT("GfxSoldierFront.png")); Next(42); return;
 case 42:
  if (Elapsed<1) return;
  if (auto* Hero=PC ? Cast<ACrosshairCharacter>(PC->GetPawn()) : nullptr) Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
  Library->PlayMap(1); Next(1); return;
 case 1:
  if (!bReady || !MapName.Contains(TEXT("L_Nuketown")) || Elapsed<10) return;
  if (!CheckRig(TEXT("Nuketown"))) return;
  Look(-2); Capture(TEXT("GfxNuketown.png")); Next(2); return;
 case 2:
 {
  if (Elapsed<2) return;
  // Laptop presets drive engine scalability and resolution; the menu row cycles them.
  auto* Replay=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>();
  FCrosshairSettings& S=Replay->GetSettings();
  for (int32 Preset=0;Preset<CrosshairGraphics::PresetCount;++Preset)
  {
   CrosshairGraphics::SelectPreset(S,Preset); CrosshairGraphics::Apply(S);
   const Scalability::FQualityLevels Levels=Scalability::GetQualityLevels();
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO preset=%s shadows=%d gi=%d resolution=%.0f rt=%d"),CrosshairGraphics::PresetName(Preset),Levels.ShadowQuality,Levels.GlobalIlluminationQuality,Levels.ResolutionQuality,int32(CrosshairGraphics::IsRayTracingActive()));
   if (!Check(Levels.ShadowQuality==Preset && Levels.GlobalIlluminationQuality==Preset && FMath::IsNearlyEqual(Levels.ResolutionQuality,float(CrosshairGraphics::PresetResolution(Preset))),
    *FString::Printf(TEXT("%s preset applies engine quality %d"),CrosshairGraphics::PresetName(Preset),Preset))) return;
   if (!Check(S.GraphicsOptions==CrosshairGraphics::PresetOptions(Preset) && !CrosshairGraphics::IsCustom(S),*FString::Printf(TEXT("%s preset fills its individual options"),CrosshairGraphics::PresetName(Preset)))) return;
  }
  {
   // Individual options override the preset, mark it Custom and reach the engine and the lighting rig.
   auto CVar=[](const TCHAR* Name){ const IConsoleVariable* V=IConsoleManager::Get().FindConsoleVariable(Name); return V ? V->GetFloat() : -1.f; };
   CrosshairGraphics::SelectPreset(S,3);
   FCrosshairGraphicsOptions& O=S.GraphicsOptions;
   O.Shadows=0; O.Textures=1; O.AntiAliasing=1; O.FrameRateLimit=90; O.bVolumetricFog=false; O.bVolumetricClouds=false; O.MotionBlur=0; O.bFilmEffects=false; O.Brightness=3; O.Sharpening=0;
   CrosshairGraphics::Apply(S);
   const Scalability::FQualityLevels Levels=Scalability::GetQualityLevels();
   const auto* Environment=World->GetSubsystem<UCrosshairEnvironmentSubsystem>();
   const FPostProcessSettings* G=Environment && Environment->Grade ? &Environment->Grade->Settings : nullptr;
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO custom shadows=%d textures=%d gi=%d aa=%.0f fps=%.0f vfog=%.0f blur=%.0f sharpen=%.1f cloudsHidden=%d grade blur=%.2f grain=%.2f bias=%.2f"),
    Levels.ShadowQuality,Levels.TextureQuality,Levels.GlobalIlluminationQuality,CVar(TEXT("r.AntiAliasingMethod")),CVar(TEXT("t.MaxFPS")),CVar(TEXT("r.VolumetricFog")),CVar(TEXT("r.MotionBlurQuality")),
    CVar(TEXT("r.Tonemapper.Sharpen")),Environment && Environment->Clouds ? int32(Environment->Clouds->IsHidden()) : -1,G ? G->MotionBlurAmount : -1.f,G ? G->FilmGrainIntensity : -1.f,G ? G->AutoExposureBias : -1.f);
   if (!Check(CrosshairGraphics::IsCustom(S) && Levels.ShadowQuality==0 && Levels.TextureQuality==1 && Levels.GlobalIlluminationQuality==3,TEXT("Individual quality options override the preset and show Custom"))) return;
   if (!Check(CVar(TEXT("r.AntiAliasingMethod"))==1.f && CVar(TEXT("t.MaxFPS"))==90.f && CVar(TEXT("r.VolumetricFog"))==0.f && CVar(TEXT("r.MotionBlurQuality"))==0.f && CVar(TEXT("r.Tonemapper.Sharpen"))==0.f,
    TEXT("Anti-aliasing, frame rate, volumetric fog, motion blur and sharpening options reach the renderer"))) return;
   if (!Check(G && Environment->Clouds && Environment->Clouds->IsHidden() && G->MotionBlurAmount==0.f && G->FilmGrainIntensity==0.f && G->VignetteIntensity==0.f && FMath::IsNearlyEqual(G->AutoExposureBias,-.05f,.001f),
    TEXT("Clouds, motion blur, film effects and brightness options reach the lighting rig"))) return;
   // Re-selecting a preset clears the custom options; an old save gets its preset's options.
   CrosshairGraphics::SelectPreset(S,3); CrosshairGraphics::Apply(S);
   if (!Check(!CrosshairGraphics::IsCustom(S) && !Environment->Clouds->IsHidden() && CVar(TEXT("r.AntiAliasingMethod"))==4.f && CVar(TEXT("t.MaxFPS"))==0.f,TEXT("Choosing a preset restores its options"))) return;
   FCrosshairSettings Old; Old.bGraphicsConfigured=true; Old.GraphicsPreset=0; Old.GraphicsVersion=0; CrosshairGraphics::Upgrade(Old);
   if (!Check(Old.GraphicsVersion==1 && Old.GraphicsOptions==CrosshairGraphics::PresetOptions(0),TEXT("Saves from before individual options get their preset's options"))) return;
   if (!Check(!CrosshairGraphics::ShouldAutoDetect(S) && !CrosshairGraphics::ShouldAutoDetect(FCrosshairSettings()),TEXT("Automated runs never auto-detect graphics"))) return;
  }
  if (auto* Menu=Cast<ACrosshairPlayerController>(PC))
  {
   CrosshairGraphics::SelectPreset(S,1);
   if (!Menu->bMenuOpen) Menu->ToggleMenu();
   Menu->SetMenuTab(2);
   Menu->AdjustMenuRow(Menu->GetGraphicsRow(),1);
   const bool bListed=Menu->GetVisibleMenuRows().Contains(Menu->GetGraphicsRow()+1);
   // Every individual option has a row; Left/Right on the Shadows row lowers shadows and marks the preset Custom.
   const int32 ShadowRow=Menu->GetGraphicsRow()+ACrosshairPlayerController::GraphicsOptionRow+CrosshairGraphics::Shadows;
   int32 OptionRows=0;
   for (int32 i=ACrosshairPlayerController::GraphicsOptionRow;i<ACrosshairPlayerController::GraphicsRowCount;++i) OptionRows+=Menu->GetVisibleMenuRows().Contains(Menu->GetGraphicsRow()+i);
   Menu->AdjustMenuRow(ShadowRow,-1);
   const bool bShadowRow=S.GraphicsOptions.Shadows==1 && CrosshairGraphics::IsCustom(S) && Scalability::GetQualityLevels().ShadowQuality==1;
   Menu->AdjustMenuRow(ShadowRow,1);
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO menu option rows=%d shadowRow=%d custom after undo=%d"),OptionRows,int32(bShadowRow),int32(CrosshairGraphics::IsCustom(S)));
   Menu->ToggleMenu();
   if (!Check(bListed,TEXT("Graphics tab lists the ray tracing toggle"))) return;
   if (!Check(OptionRows==CrosshairGraphics::OptionCount && bShadowRow && !CrosshairGraphics::IsCustom(S),TEXT("Graphics tab lists every option and its rows change them"))) return;
   // LAN setup tab: type a username with the keyboard, and bot rows hide when bots are off.
   if (!Menu->bMenuOpen) Menu->ToggleMenu();
   Menu->SetMenuTab(9);
   const int32 L=Menu->GetLanRow();
   S.PlayerName=TEXT("Ab"); S.Lan.Match.bBots=true;
   const bool bBotRows=Menu->GetVisibleMenuRows().Contains(L+5);
   Menu->ActivateMenuRow(L);
   auto Press=[&](FKey K){ Menu->InputKey(FInputKeyEventArgs::CreateSimulated(K,IE_Pressed,1.f)); };
   Press(EKeys::BackSpace); Press(EKeys::C); Press(EKeys::Seven); Press(EKeys::Enter);
   const bool bTyped=S.PlayerName==TEXT("Ac7") && !Menu->bEditingName;
   Menu->AdjustMenuRow(L+3,1);
   const bool bHidden=!S.Lan.Match.bBots && !Menu->GetVisibleMenuRows().Contains(L+5);
   Menu->AdjustMenuRow(L+3,1);
   Menu->ToggleMenu();
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO LAN setup name=%s botrows=%d hidden=%d"),*S.PlayerName,int32(bBotRows),int32(bHidden));
   if (!Check(bBotRows && bTyped && bHidden,TEXT("LAN setup tab types a username and hides bot rows when bots are off"))) return;
   if (!Check(S.GraphicsPreset==2 && Scalability::GetQualityLevels().ShadowQuality==2,TEXT("Graphics menu row changes the preset"))) return;
  }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO ray tracing supported=%d"),int32(CrosshairGraphics::IsRayTracingSupported()));
  CrosshairGraphics::SelectPreset(S,3); S.bRayTracing=false; CrosshairGraphics::Apply(S);
  Next(10); return;
 }
 case 10:
 {
  if (Elapsed<4) return;
  if (!Check(!CrosshairGraphics::IsRayTracingActive(),TEXT("Ray tracing turns off"))) return;
  Look(-2); Capture(TEXT("GfxNuketownRayTracingOff.png"));
  FCrosshairSettings& S=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>()->GetSettings();
  S.bRayTracing=true; CrosshairGraphics::Apply(S);
  Next(11); return;
 }
 case 11:
 {
  if (Elapsed<4) return;
  if (!Check(CrosshairGraphics::IsRayTracingActive()==CrosshairGraphics::IsRayTracingSupported(),TEXT("Ray tracing turns back on where the GPU supports it"))) return;
  Capture(TEXT("GfxNuketownRayTracingOn.png"));
  Next(12); return;
 }
 case 12:
  if (Elapsed<2) return;
  Library->PlayMap(2); Next(3); return;
 case 3:
  if (!bReady || !MapName.Contains(TEXT("L_Grid")) || Elapsed<10) return;
  if (!CheckRig(TEXT("Grid"))) return;
  Look(-2); ProbeArms(TEXT("Grid")); Capture(TEXT("GfxGrid.png")); Next(20); return;
 case 20:
  if (Elapsed<2) return;
  if (!Check(Library->MapName(3)==TEXT("Space Station") && Library->PlayMap(3),TEXT("Space Station loads from the map list"))) return;
  Next(21); return;
 case 21:
 {
  if (!bReady || !MapName.Contains(TEXT("L_SpaceStation")) || Elapsed<10) return;
  // The station brings its own vacuum lighting: the shared Earth-sky rig must stay out.
  const auto* Environment=World->GetSubsystem<UCrosshairEnvironmentSubsystem>();
  int32 Suns=0,Spawns=0,Skies=0;
  for (TActorIterator<ADirectionalLight> It(World);It;++It) if (It->GetLightComponent() && It->GetLightComponent()->CastShadows) ++Suns;   // the shadowless planet-shine fill is not a sun
  for (TActorIterator<ACrosshairSpawnPoint> It(World);It;++It) ++Spawns;
  for (TActorIterator<ASkyAtmosphere> It(World);It;++It) ++Skies;
  if (const APawn* Body=PC->GetPawn()) { FHitResult Floor; FCollisionQueryParams Ignore; Ignore.AddIgnoredActor(Body); const bool bFloor=World->LineTraceSingleByChannel(Floor,Body->GetActorLocation(),Body->GetActorLocation()-FVector(0,0,500),ECC_Visibility,Ignore); UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO Space Station pawn=%s velocity=%s floor=%d %s"),*Body->GetActorLocation().ToString(),*Body->GetVelocity().ToString(),int32(bFloor),bFloor && Floor.GetActor() ? *Floor.GetActor()->GetName() : TEXT("-")); }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_INFO Space Station suns=%d atmospheres=%d spawns=%d rig=%d"),Suns,Skies,Spawns,int32(Environment && Environment->IsApplied()));
  if (!Check(Environment && !Environment->IsApplied() && Suns==1 && Skies==0,TEXT("Space Station keeps its own vacuum lighting"))) return;
  if (!Check(PC->GetPawn() && PC->GetPawn()->GetActorLocation().Z<5000.f,TEXT("Space Station spawns the player on the station deck, not on the sky"))) return;
  if (!Check(Spawns==21 && ACrosshairMatchGameMode::IsMatchMap(MapName),TEXT("Space Station keeps Nuketown's 21 match spawns"))) return;
  Look(-2); Capture(TEXT("GfxSpaceStation.png")); Next(22); return;
 }
 case 22:
  if (Elapsed<2) return;
  // Rise above the rooftops for a clear view of the sky.
  if (auto* Body=PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr) { Body->GetCharacterMovement()->SetMovementMode(MOVE_Flying); Body->SetActorLocation(Body->GetActorLocation()+FVector(0,0,1300)); }
  if (PC) PC->SetControlRotation(FRotator(8,-20,0));   // toward the planet drawn in the sky
  Next(23); return;
 case 23:
  if (Elapsed<2.5) return;
  Capture(TEXT("GfxSpaceStationPlanet.png")); Next(24); return;
 case 24:
  if (Elapsed<2) return;
  Next(4); return;
 case 4:
 {
  if (Elapsed<2) return;
  FString Error;
  if (!Check(Library->Import(FPaths::ProjectDir()/TEXT("ContentSource/UserMapsExample/map.json"),Error),*(TEXT("Example user map imports: ")+Error))) return;
  if (!Check(Library->PlayMap(Library->MapCount()-1),TEXT("Imported map loads"))) return;
  Next(5); return;
 }
 case 5:
  if (!bReady || !MapName.Contains(TEXT("L_UserMap")) || Elapsed<8) return;
  if (!CheckRig(TEXT("Imported user map"))) return;
  Look(-6); Capture(TEXT("GfxImported.png")); Next(6); return;
 case 6:
  if (Elapsed<3) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_GRAPHICS_OK")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
 default: return;
 }
}
bool UCrosshairMatchTest::TickRealInput(const TCHAR* Who)
{
 // Real keys through the controller, as a player presses them: the input mapping, not test shortcuts, must move and aim the soldier.
 auto* Menu=Cast<ACrosshairPlayerController>(GetWorld()->GetFirstPlayerController());
 auto* Mine=Menu ? Cast<ACrosshairCharacter>(Menu->GetPawn()) : nullptr;
 if (InputPhaseAt==0) InputPhaseAt=FPlatformTime::Seconds();
 const double Now=FPlatformTime::Seconds(),Waited=Now-InputPhaseAt;
 auto Key=[&](FKey K,EInputEvent Event){ Menu->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Released ? 0.f : 1.f)); };
 auto Phase=[&](int32 NewPhase){ InputPhase=NewPhase; InputPhaseAt=Now; };
 auto Fail=[&](const FString& What){ UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO %s: %s"),Who,*What); Check(false,*What); return false; };
 if (!Mine || Mine->Health->bDead || Menu->bMenuOpen) { if (Waited>20) return Fail(TEXT("Soldier ready for the real input check")); return false; }
 ACrosshairWeapon* Weapon=Mine->Inventory->GetCurrent();
 // A switched-to weapon is ready once this machine sees the draw finished and shows that weapon in hand.
 auto Ready=[&](const ACrosshairWeapon* W){ return W && W==Weapon && !W->IsSwitching() && Mine->Inventory->GetPresentationWeapon()==W; };
 switch (InputPhase)
 {
 case 0: InputFrom=Mine->GetActorLocation(); Key(EKeys::W,IE_Pressed); Phase(1); return false;
 case 1:
 {
  if (Waited<1.5) return false;
  Key(EKeys::W,IE_Released);
  const float Moved=FVector::Dist2D(InputFrom,Mine->GetActorLocation());
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO %s: holding W moved the soldier %.0f cm"),Who,Moved);
  if (Moved<100.f) return Fail(FString(Who)+TEXT(" walks forward with the W key at the start of the match"));
  Key(EKeys::RightMouseButton,IE_Pressed); Phase(2); return false;
 }
 case 2:
  if (Mine->GetAimAlpha()<.95f) { if (Waited>4) { Key(EKeys::RightMouseButton,IE_Released); return Fail(FString::Printf(TEXT("%s aims down sights with the right mouse button (aim %.2f, switching %d)"),Who,Mine->GetAimAlpha(),Weapon && Weapon->IsSwitching())); } return false; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS %s aims down sights with the right mouse button after %.2fs (%s)"),Who,Waited,Weapon && Weapon->Definition ? *Weapon->Definition->DisplayName.ToString() : TEXT("-"));
  Key(EKeys::RightMouseButton,IE_Released); InputWeapon=Weapon; Phase(3); return false;
 case 3: if (Waited>.5) { Key(EKeys::Two,IE_Pressed); Key(EKeys::Two,IE_Released); Phase(4); } return false;
 case 4: case 5:
 {
  // 4: switched to the secondary; 5: back to the primary (the weapon the match continues with).
  const bool bBack=InputPhase==5;
  if ((Weapon==InputWeapon.Get())!=bBack || !Ready(Weapon))
  {
   if (Waited>4) return Fail(FString::Printf(TEXT("%s switches weapons and holds the new one (current %s, in hand %s, switching %d)"),Who,
    Weapon && Weapon->Definition ? *Weapon->Definition->DisplayName.ToString() : TEXT("-"),
    Mine->Inventory->GetPresentationWeapon() && Mine->Inventory->GetPresentationWeapon()->Definition ? *Mine->Inventory->GetPresentationWeapon()->Definition->DisplayName.ToString() : TEXT("-"),Weapon && Weapon->IsSwitching()));
   return false;
  }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS %s switched to %s in %.2fs; that weapon is in hand with its own ammo %d/%d"),Who,*Weapon->Definition->DisplayName.ToString(),Waited,Weapon->Ammo,Weapon->Definition->MagazineSize);
  if (bBack) { InputPhase=0; return true; }
  Key(EKeys::One,IE_Pressed); Key(EKeys::One,IE_Released); Phase(5); return false;
 }
 default: return true;
 }
}
void UCrosshairMatchTest::TickLan()
{
 UWorld* World=GetWorld();
 auto* Session=GetGameInstance()->GetSubsystem<UCrosshairMatchSession>();
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 const APlayerController* PC=World->GetFirstPlayerController();
 const ACrosshairMatchState* Match=ACrosshairMatchState::Get(World);
 if (FPlatformTime::Seconds()-Started>600) { Check(false,TEXT("LAN test timeout")); return; }
 // Both sides run forward sprinting so each can check how the other player moves.
 auto RunForward=[&]()
 {
  auto* Mine=PC ? Cast<ACrosshairCharacter>(PC->GetPawn()) : nullptr;
  // Run along the open street of Nuketown / Space Station so cover never stalls the run.
  if (Mine && !Mine->Health->bDead)
  {
   // Latched goal: run to one end of the street, then the other, so the soldier never stalls or dithers.
   const FVector Ends[2]={FVector(-600,-300,0),FVector(-600,2900,0)};
   if (RunGoal.IsZero() || FVector::Dist2D(Mine->GetActorLocation(),RunGoal)<300.f)
    RunGoal=FVector::Dist2D(Mine->GetActorLocation(),Ends[0])>FVector::Dist2D(Mine->GetActorLocation(),Ends[1]) ? Ends[0] : Ends[1];
   Mine->SetBotInput(false,true);
   Mine->AddMovementInput((RunGoal-Mine->GetActorLocation()).GetSafeNormal2D());
  }
  return Mine;
 };
 if (HasMatchTestFlag(TEXT("CrosshairLanHost")))
 {
  if (Step==0)
  {
   if (!PC || !PC->GetPawn() || Elapsed<=1) return;
   // Host setup as a player would choose it on the LAN tab: username, Space Station, no bots, four players.
   FCrosshairSettings& S=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>()->GetSettings();
   S.PlayerName=TEXT("HostAce"); S.Lan.Match.Mode=ECrosshairMatchMode::KillConfirmed; S.Lan.Match.Map=ECrosshairMatchMap::SpaceStation; S.Lan.Match.bBots=false; S.Lan.MaxPlayers=4;
   Check(Session->HostLanMatch(),TEXT("Host starts a LAN session")); Next(1); return;
  }
  if (!Match || World->GetNetMode()!=NM_ListenServer) return;
  int32 Humans=0; for (APlayerState* Player:Match->PlayerArray) Humans+=Player && !Player->IsABot() && !Player->IsOnlyASpectator() ? 1 : 0;
  if (Step==1) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_HOST_READY")); Next(2); }
  if (Step==2)
  {
   if (Humans<2) return;
   if (!Check(Session->HasLanSession(),TEXT("Host sees a second human player join over LAN"))) return;
   const auto* Mode=World->GetAuthGameMode<ACrosshairMatchGameMode>();
   int32 Bots=0; for (APlayerState* Player:Match->PlayerArray) Bots+=Player && Player->IsABot() ? 1 : 0;
   if (!Check(Mode && Mode->IsLanMatch() && Mode->GetMaxHumans()==4 && !Mode->GetOptions().bBots && Bots==0 && World->GetMapName().Contains(TEXT("L_SpaceStation")),TEXT("LAN setup applies: Space Station, bots off, four players"))) return;
   if (!Check(Match->bInLobby && Match->IsKillConfirmed() && !PC->GetPawn(),TEXT("Both players wait in the Kill Confirmed lobby before the match starts"))) return;
   Next(30); return;
  }
  if (Step==31)
  {
   // The joined player picks Alpha from their lobby; the host then starts the match.
   if (Match->CountHumans(CrosshairMatchRules::Alpha)<2) { if (Elapsed>30) Check(false,TEXT("Host sees the joined player's team choice")); return; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Host sees the joined player switch to Alpha"));
   auto* Host=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
   if (!Check(Host && Host->bLobbyScreen && Host->GetVisibleMenuRows().Contains(Host->LobbyStartRow),TEXT("The host's lobby shows Start match"))) return;
   // The host takes Bravo so the two players are enemies for the combat check.
   Host->AdjustMenuRow(Host->LobbyTeamRow,1);
   Next(33); return;
  }
  if (Step==33)
  {
   if (Match->CountHumans(CrosshairMatchRules::Alpha)!=1 || Match->CountHumans(CrosshairMatchRules::Bravo)!=1) { if (Elapsed>10) Check(false,TEXT("Host switches to Bravo in the lobby")); return; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Host switched to Bravo: one player per team"));
   auto* Host=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
   Host->ActivateMenuRow(Host->LobbyStartRow);
   Next(32); return;
  }
  if (Step>=48)
  {
   // Back in the same lobby with the same player, still hosting; then the host changes the setup there.
   auto* Host=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
   const int32 L=Host ? Host->GetLanRow() : 0;
   const auto& Lan=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>()->GetSettings().Lan.Match;
   if (Step==48)
   {
    if (!Host || !Match->bInLobby || !Host->bLobbyScreen || Humans<2 || PC->GetPawn()) { if (Elapsed>60) Check(false,TEXT("After the match everyone returns to the same lobby")); return; }
    // Let the joined player look at the lobby before the setup changes.
    if (WorldMark<=0) WorldMark=FPlatformTime::Seconds();
    if (FPlatformTime::Seconds()-WorldMark<5) return;
    if (!Check(Session->HasLanSession() && Match->MapName==TEXT("Space Station") && Match->IsKillConfirmed(),TEXT("After the match everyone returns to the same lobby (same map, mode and session)"))) return;
    Host->ActivateMenuRow(Host->LobbySetupRow);
    const TArray<int32> Rows=Host->GetVisibleMenuRows();
    if (!Check(Host->MenuTab==9 && Rows.Contains(L+1) && Rows.Contains(L+2) && !Rows.Contains(L) && !Rows.Contains(Host->GetBotMatchRow()+7),TEXT("The host's Match settings show the LAN setup without username, host or search"))) return;
    Host->AdjustMenuRow(L+1,1);   // next mode
    Host->ToggleMenu();           // back to the lobby applies it
    Next(49); return;
   }
   if (Step==49)
   {
    if (Match->Mode!=Lan.Mode || !Host || !Host->bLobbyScreen) { if (Elapsed>10) Check(false,TEXT("A new mode applies to the lobby")); return; }
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The host's new mode applies in the lobby: %s (%s)"),*UCrosshairBotMatch::ModeName(Match->Mode),*Match->LobbyInfo);
    if (!Check(Match->MapName==TEXT("Space Station") && Match->bInLobby,TEXT("A mode change keeps everyone in this lobby"))) return;
    Host->ActivateMenuRow(Host->LobbySetupRow);
    Host->AdjustMenuRow(L+2,-1);  // previous map: not Space Station
    Host->ToggleMenu();
    Next(50); return;
   }
   if (Step==50)
   {
    if (!Host || !Match->bInLobby || Match->MapName==TEXT("Space Station") || Humans<2 || !Host->bLobbyScreen) { if (Elapsed>60) Check(false,TEXT("A new map reloads the lobby with everyone")); return; }
    if (!Check(Match->Mode==Lan.Mode && Session->HasLanSession(),TEXT("A new map reloads the lobby there, with everyone and the chosen mode"))) return;
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The lobby moved to %s with both players"),*Match->MapName);
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_HOST_OK")); Next(51); return;
   }
   // Stay up briefly so the joined player can confirm the new lobby on their side.
   if (Elapsed>10) { bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); }
   return;
  }
  if (Step>=40)
  {
   // Combat: the joined player shoots the host. The host decides the hit and applies the weapon's match damage.
   auto* HostPawn=Cast<ACrosshairCharacter>(PC->GetPawn());
   auto* Host=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
   ACrosshairCharacter* Joined=nullptr;
   for (TActorIterator<ACrosshairCharacter> It(World);It;++It) if (*It!=HostPawn && !It->IsBot()) Joined=*It;
   if (Step==40)
   {
    if (!HostPawn || !Joined) { if (Elapsed>20) Check(false,TEXT("Both soldiers alive for the combat check")); return; }
    if (!Check(Joined->Inventory->PrimaryIndex==2 && Joined->Inventory->SecondaryIndex==3,TEXT("The joined player's own class (SMG + pistol) is applied on the host"))) return;
    // The joined player switched weapons with real keys earlier; the put-away weapon must finish stowing here too.
    bool bStuck=false; for (const ACrosshairWeapon* W:Joined->Inventory->Weapons) bStuck|=W && W->bStowing;
    if (!Check(!bStuck,TEXT("The joined player's put-away weapon finishes stowing on the host"))) return;
    // Stand both on the street, 8 m apart and facing each other, where nothing (cars, barriers) is between them.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairLanCombat),false); Params.AddIgnoredActor(HostPawn); Params.AddIgnoredActor(Joined);
    FVector HostSpot=FVector::ZeroVector,JoinedSpot=FVector::ZeroVector;
    for (float X:{-600.f,-400.f,-800.f,-200.f,-1000.f})
    {
     for (float Y=2900.f;Y>=500.f && HostSpot.IsZero();Y-=200.f)
     {
      FHitResult A,B,Blocked;
      if (!World->LineTraceSingleByChannel(A,FVector(X,Y,3000),FVector(X,Y,-3000),ECC_Visibility,Params) || !World->LineTraceSingleByChannel(B,FVector(X,Y-800,3000),FVector(X,Y-800,-3000),ECC_Visibility,Params)) continue;
      const FVector AStand=A.ImpactPoint+FVector(0,0,97),BStand=B.ImpactPoint+FVector(0,0,97);
      if (FMath::Abs(AStand.Z-BStand.Z)>30.f) continue;
      // Eye and muzzle height to the chest, and eye to eye.
      bool bClear=true;
      for (const FVector& From:{BStand+FVector(0,0,64),BStand+FVector(0,0,54)}) for (const FVector& To:{AStand+FVector(0,0,40),AStand+FVector(0,0,64)})
       bClear&=!World->LineTraceSingleByChannel(Blocked,From,To,ECC_Visibility,Params);
      if (bClear) { HostSpot=AStand; JoinedSpot=BStand; }
     }
     if (!HostSpot.IsZero()) break;
    }
    if (!Check(!HostSpot.IsZero(),TEXT("A clear 8 m firing lane exists on the street"))) return;
    HostPawn->SetActorLocationAndRotation(HostSpot,FRotator(0,-90,0),false,nullptr,ETeleportType::TeleportPhysics);
    Joined->SetActorLocationAndRotation(JoinedSpot,FRotator(0,90,0),false,nullptr,ETeleportType::TeleportPhysics);
    HostPawn->GetCharacterMovement()->StopMovementImmediately(); Joined->GetCharacterMovement()->StopMovementImmediately();
    HostPawn->SetBotInput(false,false);
    HostPawn->Health->Health=HostPawn->Health->MaxHealth; LanHealthBefore=HostPawn->Health->Health;
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO combat: host at %s, joined player at %s"),*HostPawn->GetActorLocation().ToCompactString(),*Joined->GetActorLocation().ToCompactString());
    Next(41); return;
   }
   if (Step==41)
   {
    if (!HostPawn || !Joined || HostPawn->Health->Health>=LanHealthBefore) { if (Elapsed>60) Check(false,TEXT("The joined player's shot reaches the host")); return; }
    const ACrosshairWeapon* Weapon=Joined->Inventory->GetCurrent();
    const float Dealt=LanHealthBefore-HostPawn->Health->Health;
    const float Distance=FVector::Dist(Joined->GetPawnViewLocation(),HostPawn->GetActorLocation());
    const float Expected=Weapon && Weapon->Definition ? CrosshairRules::MatchDamage(*Weapon->Definition,Distance,CrosshairRules::EHitZone::Body) : -1.f;
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO joined player's %s hit the host for %.1f at %.1f m (expected %.1f)"),Weapon && Weapon->Definition ? *Weapon->Definition->DisplayName.ToString() : TEXT("-"),Dealt,Distance/100.f,Expected);
    if (!Check(HostPawn->Health->LastAttacker.Get()==Joined->GetController(),TEXT("The host credits the damage to the joined player"))) return;
    if (!Check(FMath::IsNearlyEqual(Dealt,Expected,.5f) && !HostPawn->Health->bDead,TEXT("The joined player's SMG deals its match damage (35 at 8 m) and does not one-shot"))) return;
    // Leave one more shot's worth of health so the next hit is the kill.
    HostPawn->Health->Health=30.f; HostPawn->Health->LastDamageAt=World->GetTimeSeconds();
    Next(42); return;
   }
   if (Step==42)
   {
    if (!HostPawn || !HostPawn->Health->bDead) { if (Elapsed>30) Check(false,TEXT("The joined player kills the host")); return; }
    const auto* Shooter=Joined ? Joined->GetPlayerState<ACrosshairMatchPlayerState>() : nullptr;
    bool bTag=false; for (TActorIterator<ACrosshairDogTag> It(World);It;++It) bTag|=It->VictimTeam==CrosshairMatchRules::Bravo;
    if (!Check(HostPawn->Health->KilledBy==TEXT("ClientBee") && Shooter && Shooter->Kills==1,TEXT("The kill is credited to the joined player"))) return;
    if (!Check(bTag,TEXT("The joined player's kill drops the host's dog tag"))) return;
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The joined player kills the host")); Next(43); return;
   }
   // After the respawn the host's new soldier must have controls too (the playtest's host never moved again).
   // This also keeps the host up while the joined player confirms the kill on their side.
   if (Step==43)
   {
    // Killed by the joined player: the host watches their killcam, then respawns when it ends.
    if (HostPawn && HostPawn->Health->bDead && Host->Killcam->IsPlaying() && Host->Killcam->KillerName==TEXT("ClientBee")) bSawKillcam=true;
    if (!HostPawn || HostPawn->Health->bDead) { if (Elapsed>20) Check(false,TEXT("Host respawns after being killed")); return; }
    if (InputPhase==0 && InputPhaseAt==0 && !Check(bSawKillcam,TEXT("The host sees the joined player's killcam before respawning"))) return;
    if (TickRealInput(TEXT("Host after respawn"))) { bSawKillcam=false; Next(44); }
    return;
   }
   if (Step==44)
   {
    // The host kills the joined player, whose machine plays its own killcam; they skip it with F.
    if (!HostPawn || !Joined || Joined->Health->bDead) { if (Elapsed>20) Check(false,TEXT("Joined player alive for their killcam")); return; }
    if (Elapsed<2) return;
    if (!Check(Joined->Health->ApplyDamage(1000.f,PC->GetPawn()->GetController(),HostPawn->Inventory->GetCurrent(),false,TEXT("Bolt-Action Sniper"))>0,TEXT("The host kills the joined player"))) return;
    KillcamVictim=Joined; LanFiredAt=FPlatformTime::Seconds();
    Next(45); return;
   }
   if (Step==45)
   {
    ACrosshairCharacter* Back=nullptr;
    for (TActorIterator<ACrosshairCharacter> It(World);It;++It) if (*It!=HostPawn && !It->IsBot() && *It!=KillcamVictim.Get() && !It->Health->bDead) Back=*It;
    if (!Back) { if (Elapsed>15) Check(false,TEXT("The joined player respawns after their killcam")); return; }
    const double Down=FPlatformTime::Seconds()-LanFiredAt;
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO joined player respawned %.2fs after the death"),Down);
    // Watching the whole killcam takes about 6.6 s; respawning sooner means their skip reached the host.
    if (!Check(Down<6.0,TEXT("The joined player's killcam skip (F) reaches the host and they respawn early"))) return;
    Next(46); return;
   }
   if (Step==46)
   {
    // End the match; on the results screen the host presses Enter to take everyone back to the lobby.
    if (Elapsed<2) return;
    World->GetAuthGameMode<ACrosshairMatchGameMode>()->EndMatch(TEXT("Test end"));
    if (!Check(Match->bMatchOver && Match->bLanMatch && Match->ResultsEndAt>Match->GetServerWorldTimeSeconds(),TEXT("The LAN results screen counts down to the lobby"))) return;
    Next(47); return;
   }
   if (Step==47)
   {
    if (Elapsed<3) return;
    Host->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::Enter,IE_Pressed,1.f));
    Next(48); return;
   }
   return;
  }
  if (Step==32)
  {
   if (Match->bInLobby || !PC->GetPawn()) { if (Elapsed>20) Check(false,TEXT("Host starts the match from the lobby")); return; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Host started the match from the lobby")); Next(34); return;
  }
  if (Step==34)
  {
   // The host is a listen server: its soldier spawns after play began, so its controls must still arrive.
   if (TickRealInput(TEXT("Host"))) Next(3);
   return;
  }
  if (Step==30)
  {
   // Each machine sends its own username; wait for the client's to arrive.
   TSet<FString> Names; for (APlayerState* Player:Match->PlayerArray) if (Player) Names.Add(Player->GetPlayerName());
   if (!(Names.Contains(TEXT("HostAce")) && Names.Contains(TEXT("ClientBee")))) { if (Elapsed>10) Check(false,TEXT("Usernames reach the host")); return; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Usernames reach the host: HostAce and ClientBee")); Next(31); return;
  }
  // The joined player's pawn as simulated on the host: sprint intent must arrive, or the host corrects them to walk speed.
  const ACrosshairCharacter* Mine=RunForward();
  if (Mine && int32(Elapsed/3)>LanStanceTicks) { LanStanceTicks=int32(Elapsed/3); const_cast<ACrosshairCharacter*>(Mine)->PronePressed(); }
  for (TActorIterator<ACrosshairCharacter> It(World);It;++It)
   if (*It!=Mine && !It->IsBot())
   {
    RemoteSpeedMax=FMath::Max(RemoteSpeedMax,float(It->GetVelocity().Size2D()));
    bSawRemoteStance|=It->Stance->IsActive() && It->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()<60.f;
   }
  if (Elapsed<20) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO host saw the joined player's top speed %.0f cm/s"),RemoteSpeedMax);
  if (!Check(RemoteSpeedMax>=560.f,TEXT("Joined player's sprint is simulated at sprint speed on the host (no walk-speed correction)"))) return;
  if (!Check(bSawRemoteStance,TEXT("The joined player's prone or dive reaches the host with the low capsule"))) return;
  Next(40); return;
 }
 switch (Step)
 {
 case 0:
  if (PC && PC->GetPawn() && Elapsed>3)
  {
   // Join with this machine's own class: SMG primary, AR secondary.
   FCrosshairSettings& S=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>()->GetSettings();
   S.PlayerName=TEXT("ClientBee");
   if (S.Classes.IsValidIndex(S.ActiveClass)) { S.Classes[S.ActiveClass].Primary=2; S.Classes[S.ActiveClass].Secondary=3; }
   Session->FindLanMatches(); Next(1);
  }
  return;
 case 1:
  if (Session->bSearching) return;
  if (Session->LanResults.IsEmpty()) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_CLIENT_SEARCH %s"),*Session->LanStatus); Next(0); return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_CLIENT_FOUND %s"),*Session->LanResults[0]);
  if (!Check(Session->LanResults[0].Contains(TEXT("HostAce")) && Session->LanResults[0].Contains(TEXT("Space Station")) && Session->LanResults[0].Contains(TEXT("no bots")) && Session->LanResults[0].Contains(TEXT("/4)")),TEXT("LAN listing shows the host name, map, bots setting and player limit"))) return;
  if (!Check(Session->JoinLanMatch(0),TEXT("Client joins the first LAN match found"))) return;
  Next(2); return;
 case 2:
 {
  auto* Menu=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
  if (World->GetNetMode()!=NM_Client || !Match || !Menu || !Menu->bLobbyScreen || Elapsed<3) return;
  if (!Check(Match->PlayerArray.Num()>=2 && Match->bInLobby && !PC->GetPawn(),TEXT("Client joins the host's lobby and waits without a soldier"))) return;
  { TSet<FString> Names; for (APlayerState* Player:Match->PlayerArray) if (Player) Names.Add(Player->GetPlayerName());
    if (!(Names.Contains(TEXT("HostAce")) && Names.Contains(TEXT("ClientBee")))) { if (Elapsed>15) Check(false,TEXT("Client sees both usernames")); return; } }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Client sees both usernames on %s"),*Match->MapName);
  const TArray<int32> Rows=Menu->GetVisibleMenuRows();
  if (!Check(!Menu->IsLobbyHost() && !Rows.Contains(Menu->LobbyStartRow) && Rows.Contains(Menu->LobbyTeamRow),TEXT("A joined player's lobby offers team choice but cannot start the match"))) return;
  // Balanced on arrival (host Alpha, client Bravo); switch to the host's team.
  const auto* Me=Menu->GetPlayerState<ACrosshairMatchPlayerState>();
  if (!Check(Me && Me->Team==CrosshairMatchRules::Bravo,TEXT("The joined player is balanced onto Bravo"))) return;
  Menu->AdjustMenuRow(Menu->LobbyTeamRow,1);
  Next(4); return;
 }
 case 4:
 {
  const auto* Me=PC ? PC->GetPlayerState<ACrosshairMatchPlayerState>() : nullptr;
  if (!Me || Me->Team!=CrosshairMatchRules::Alpha) { if (Elapsed>15) Check(false,TEXT("Client's team choice reaches the host")); return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Client switched to Alpha from the lobby")); Next(5); return;
 }
 case 5:
  if (const auto* Menu=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController()); !Match || Match->bInLobby || !Menu || !Menu->GetPawn() || Menu->bMenuOpen) { if (Elapsed>60) Check(false,TEXT("Client spawns when the host starts")); return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Client's lobby closes and the soldier spawns when the host starts"));
  Next(6); return;
 case 6:
  // The client's clock started later than the host's (it waited in the lobby): draw and reload times must still line up.
  if (TickRealInput(TEXT("Client"))) Next(3);
  return;
 case 3:
 {
  // The host's soldier as seen on this client: it should move and step through walk/jog cycles, not slide.
  const ACrosshairCharacter* Mine=RunForward();
  if (Mine && int32(Elapsed/3)>LanStanceTicks) { LanStanceTicks=int32(Elapsed/3); const_cast<ACrosshairCharacter*>(Mine)->PronePressed(); }
  for (TActorIterator<ACrosshairCharacter> It(World);It;++It)
  {
   if (*It==Mine || It->IsBot()) continue;
   bSawRemoteStance|=It->Stance->IsActive() && It->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()<60.f;
   const float Speed=It->GetVelocity().Size2D();
   HostSpeedMax=FMath::Max(HostSpeedMax,Speed);
   if (const auto* Anim=Cast<UCrosshairLocomotionAnimInstance>(It->GetMesh()->GetAnimInstance()); Anim && Speed>200.f)
    HostSteppingMax=FMath::Max(HostSteppingMax,Anim->GetMovingWeight());
  }
  if (Elapsed<10) return;
  for (TActorIterator<ACrosshairCharacter> It(World);It;++It) UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO soldier %s at %s"),*GetNameSafe(It->GetPlayerState()),*It->GetActorLocation().ToString());
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO client saw the host's top speed %.0f cm/s, stepping weight %.2f"),HostSpeedMax,HostSteppingMax);
  if (!Check(HostSpeedMax>300.f,TEXT("Client sees the host player moving"))) return;
  if (!Check(HostSteppingMax>.8f,TEXT("The host's soldier plays walk/jog locomotion on the client instead of sliding"))) return;
  if (!Check(bSawRemoteStance,TEXT("The host's prone or dive reaches the client with the low capsule"))) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS Client sees the host move with walk/jog locomotion (mode=%s map=%s players=%d)"),*UCrosshairBotMatch::ModeName(Match->Mode),*Match->MapName,Match->PlayerArray.Num());
  Next(40); return;
 }
 case 40: case 41: case 42: case 43: case 44:
 {
  // Combat: shoot the host with the real fire input (left mouse) and confirm what comes back from the host.
  auto* Menu=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
  auto* Mine=Menu ? Cast<ACrosshairCharacter>(Menu->GetPawn()) : nullptr;
  ACrosshairCharacter* Host=nullptr;
  for (TActorIterator<ACrosshairCharacter> It(World);It;++It) if (*It!=Mine && !It->IsBot()) Host=*It;
  if (!Mine || !Host || !Match) { if (Elapsed>60) Check(false,TEXT("Client and host soldiers present for combat")); return; }
  const auto* Me=Menu->GetPlayerState<ACrosshairMatchPlayerState>();
  auto Click=[&](EInputEvent Event){ Menu->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,Event,Event==IE_Released ? 0.f : 1.f)); };
  auto AimAtHost=[&]{ Menu->SetControlRotation((Host->GetMesh()->GetBoneLocation(TEXT("spine_03"))-Mine->GetFirstPersonCameraComponent()->GetComponentLocation()).Rotation()); };
  if (Step==40)
  {
   // Wait for the host to stand us 8 m apart, then aim down sights.
   const float Gap=FVector::Dist2D(Mine->GetActorLocation(),Host->GetActorLocation());
   if (Gap<700.f || Gap>900.f || Mine->GetVelocity().Size2D()>10.f || Host->GetVelocity().Size2D()>10.f) { StepStarted=FPlatformTime::Seconds(); return; }
   if (Elapsed<1.5) return;
   Mine->SetBotInput(true,false);
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO combat: %.1f m from the host, weapon %s"),Gap/100.f,Mine->Inventory->GetCurrent() && Mine->Inventory->GetCurrent()->Definition ? *Mine->Inventory->GetCurrent()->Definition->DisplayName.ToString() : TEXT("-"));
   Next(41); return;
  }
  ACrosshairWeapon* Weapon=Mine->Inventory->GetCurrent();
  if (Step==41)
  {
   Mine->SetBotInput(true,false); AimAtHost();
   if (Elapsed<1.5 || Mine->GetAimAlpha()<.95f || !Weapon || Weapon->IsSwitching()) { if (Elapsed>20) Check(false,TEXT("Client aims down sights")); return; }
   AmmoBefore=Weapon->Ammo; PitchBefore=FRotator::NormalizeAxis(Menu->GetControlRotation().Pitch);
   Click(IE_Pressed); Next(42); return;
  }
  if (Step==42) { Click(IE_Released); Next(43); return; }
  if (Step==43)
  {
   // Ammo, the hit marker and recoil all come back from the host.
   const bool bAmmo=Weapon && Weapon->Ammo<AmmoBefore;
   const bool bMarker=World->GetTimeSeconds()<Mine->HitMarkerUntil;
   const bool bRecoil=FRotator::NormalizeAxis(Menu->GetControlRotation().Pitch)>PitchBefore+.1f;
   if (!(bAmmo && bMarker && bRecoil)) { if (Elapsed>10) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_INFO ammo=%d marker=%d recoil=%d"),bAmmo,bMarker,bRecoil); Check(false,TEXT("The host fires the client's shot: ammo, hit marker and recoil reach the client")); } return; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The host fires the client's shot: ammo %d -> %d, hit marker shown, recoil applied"),AmmoBefore,Weapon->Ammo);
   Next(44); return;
  }
  // Keep firing single shots until the host is down, then check the kill is ours.
  if (Host->Health->bDead || (Me && Me->Kills>0))
  {
   if (!Me || Me->Kills!=1 || Match->KillFeed.IsEmpty() || Match->KillFeed.Last().Killer!=TEXT("ClientBee")) { if (Elapsed>15) Check(false,TEXT("The client sees its kill credited")); return; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The client's kill is credited: %s [%s] %s"),*Match->KillFeed.Last().Killer,*Match->KillFeed.Last().Weapon,*Match->KillFeed.Last().Victim);
   Click(IE_Released); Mine->SetBotInput(false,false);
   Next(45); return;
  }
  if (Elapsed>30) { Check(false,TEXT("The client's follow-up shot kills the host")); return; }
  AimAtHost();
  if (DamageShots) { Click(IE_Released); DamageShots=0; }
  else if (FPlatformTime::Seconds()-LanFiredAt>1.0) { Click(IE_Pressed); DamageShots=1; LanFiredAt=FPlatformTime::Seconds(); }
  return;
 }
 case 45: case 46:
 {
  // The host kills us: our own machine plays the killcam from the host's eyes, and F skips it.
  auto* Menu=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
  auto* Mine=Menu ? Cast<ACrosshairCharacter>(Menu->GetPawn()) : nullptr;
  if (Step==45)
  {
   if (!Mine || !Mine->Health->bDead || !Menu->Killcam->IsPlaying()) { if (Elapsed>40) Check(false,TEXT("The joined player's killcam plays after the host kills them")); return; }
   if (!Check(Menu->Killcam->KillerName==TEXT("HostAce") && Cast<ACameraActor>(Menu->GetViewTarget())!=nullptr,TEXT("The joined player's killcam shows the host's view"))) return;
   if (Elapsed<.5) return;
   Menu->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Pressed,1.f)); Menu->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F,IE_Released,0.f));
   if (!Check(!Menu->Killcam->IsPlaying(),TEXT("F skips the joined player's killcam"))) return;
   KillcamVictim=Mine; Next(46); return;
  }
  if (!Mine || Mine==KillcamVictim.Get() || Mine->Health->bDead) { if (Elapsed>15) Check(false,TEXT("The joined player respawns after skipping the killcam")); return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The joined player skipped the killcam and respawned"));
  Next(47); return;
 }
 case 47: case 48: case 49:
 {
  // The host ends the match and brings everyone back to the lobby, then changes the mode and the map there.
  auto* Menu=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
  if (!Match || !Menu || !Match->bInLobby || !Menu->bLobbyScreen || World->GetNetMode()!=NM_Client) { if (Elapsed>90) Check(false,TEXT("The joined player follows the host back to the lobby")); return; }
  if (Step==47)
  {
   if (!Check(Match->MapName==TEXT("Space Station") && !Menu->GetPawn(),TEXT("The joined player is back in the same lobby after the match"))) return;
   Next(48); return;
  }
  if (Step==48)
  {
   if (Match->IsKillConfirmed()) { if (Elapsed>30) Check(false,TEXT("The joined player sees the host's new mode")); return; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The joined player sees the host's new mode: %s"),*UCrosshairBotMatch::ModeName(Match->Mode));
   Next(49); return;
  }
  if (Match->MapName==TEXT("Space Station")) { if (Elapsed>90) Check(false,TEXT("The joined player follows the lobby to the new map")); return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_PASS The joined player followed the lobby to %s"),*Match->MapName);
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_LAN_CLIENT_OK mode=%s map=%s"),*UCrosshairBotMatch::ModeName(Match->Mode),*Match->MapName);
  bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
 }
 default: return;
 }
}
void UCrosshairMatchTest::Tick(float Delta)
{
 UWorld* World=GetWorld(); if (!World || !World->IsGameWorld() || bDone) return;
 if (GetGameInstance()->GetSubsystem<UCrosshairStartup>()->IsPreparing()) { Started=StepStarted=FPlatformTime::Seconds(); return; }
 if (FPlatformTime::Seconds()-Started>480) { Check(false,TEXT("Timeout")); return; }
 if (HasMatchTestFlag(TEXT("CrosshairSoldierProbe"))) { ProbeSoldier(); return; }
 if (HasMatchTestFlag(TEXT("CrosshairMatchLayoutProbe"))) { TickProbe(); return; }
 if (HasMatchTestFlag(TEXT("CrosshairNavProbe"))) { TickNavProbe(); return; }
 if (HasMatchTestFlag(TEXT("CrosshairMovementSmoke"))) { TickMovement(); return; }
#if WITH_EDITOR
 if ((HasMatchTestFlag(TEXT("CrosshairMovementVisual")) || HasMatchTestFlag(TEXT("CrosshairMenuVisual"))) && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return;
#endif
 if (HasMatchTestFlag(TEXT("CrosshairMovementVisual"))) { TickMovementVisual(); return; }
 if (HasMatchTestFlag(TEXT("CrosshairMenuVisual"))) { TickMenuVisual(); return; }
 if (HasMatchTestFlag(TEXT("CrosshairOnlineHost")) || HasMatchTestFlag(TEXT("CrosshairOnlineClient"))) { TickOnline(); return; }
 if (HasMatchTestFlag(TEXT("CrosshairLanHost")) || HasMatchTestFlag(TEXT("CrosshairLanClient"))) { TickLan(); return; }
 // The rejected Testing-map match lasts a single frame; observe it before any visual-harness wait.
 if (Step==1)
  if (const auto* Rejecting=World->GetAuthGameMode<ACrosshairMatchGameMode>(); Rejecting && World->GetMapName().Contains(TEXT("L_Practice")))
  {
   const ACrosshairMatchState* State=ACrosshairMatchState::Get(World);
   int32 Count=0; for (TActorIterator<ACrosshairCharacter> It(World);It;++It) ++Count;
   bSawInvalid=bSawInvalid || (Rejecting->bInvalidMap && State && State->bMatchOver && Count<=1);
   return;
  }
#if WITH_EDITOR
 if ((HasMatchTestFlag(TEXT("CrosshairMatchVisual")) || HasMatchTestFlag(TEXT("CrosshairGraphicsCheck"))) && GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) return;
#endif
 if (HasMatchTestFlag(TEXT("CrosshairGraphicsCheck"))) { TickGraphics(); return; }
 const double Elapsed=FPlatformTime::Seconds()-StepStarted;
 auto Capture=[&](const TCHAR* Name){ if (HasMatchTestFlag(TEXT("CrosshairMatchVisual"))) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Screenshots")/Name,false,false); };
 auto* Replay=GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>();
 auto* Session=GetGameInstance()->GetSubsystem<UCrosshairMatchSession>();
 FCrosshairBotMatchOptions& Options=Replay->GetSettings().BotMatch;
 auto* PC=Cast<ACrosshairPlayerController>(World->GetFirstPlayerController());
 auto* Pawn=PC ? Cast<ACrosshairCharacter>(PC->GetPawn()) : nullptr;
 ACrosshairMatchState* Match=ACrosshairMatchState::Get(World);
 auto* Mode=World->GetAuthGameMode<ACrosshairMatchGameMode>();
 const FString MapName=World->GetMapName();
 auto* Me=PC ? PC->GetPlayerState<ACrosshairMatchPlayerState>() : nullptr;
 auto Characters=[&]{ TArray<ACrosshairCharacter*> Result; for (TActorIterator<ACrosshairCharacter> It(World);It;++It) Result.Add(*It); return Result; };
 auto NearestSpawn=[&](const FVector& At,float& Distance)->ACrosshairSpawnPoint*
 {
  ACrosshairSpawnPoint* Best=nullptr; Distance=FLT_MAX;
  if (Mode) for (ACrosshairSpawnPoint* Point:Mode->GetSpawnPoints()) if (Point && FVector::Dist(Point->GetActorLocation(),At)<Distance) { Distance=FVector::Dist(Point->GetActorLocation(),At); Best=Point; }
  return Best;
 };
 auto LiveBot=[&](int32 Team)->ACrosshairCharacter*
 {
  for (ACrosshairCharacter* Character:Characters())
  {
   const auto* State=Character->GetPlayerState<ACrosshairMatchPlayerState>();
   if (Character->IsBot() && !Character->Health->bDead && State && (Team<0 || State->Team==Team)) return Character;
  }
  return nullptr;
 };
 auto Key=[&](FKey K,EInputEvent Event){ PC->InputKey(FInputKeyEventArgs::CreateSimulated(K,Event,Event==IE_Released ? 0.f : 1.f)); };
 // Every spawn must stand on ground with a clear capsule, lie on the navmesh and reach the
 // other spawns by a complete path (catches points outside the playable area).
 auto NavReady=[&]
 {
  // Runtime generation may not have queued tiles yet, so require real coverage at the map hub.
  UNavigationSystemV1* Navigation=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
  if (!Navigation || !Navigation->GetDefaultNavDataInstance() || Navigation->IsNavigationBuildInProgress()) return false;
  FNavLocation Hub;
  for (TActorIterator<APlayerStart> It(World);It;++It) return Navigation->ProjectPointToNavigation(It->GetActorLocation(),Hub,FVector(300,300,400));
  return false;
 };
 auto ValidateSpawns=[&](const TCHAR* Map)->bool
 {
  UNavigationSystemV1* Navigation=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
  if (!Mode || !NavReady()) return Check(false,TEXT("Match navmesh is built"));
  FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairSpawnCheck),false);
  for (ACrosshairCharacter* Character:Characters()) Params.AddIgnoredActor(Character);
  const TArray<TObjectPtr<ACrosshairSpawnPoint>>& Points=Mode->GetSpawnPoints();
  // Reachability target: the map's central practice start, which is in the main play space.
  FVector Hub=Points[0]->GetActorLocation();
  for (TActorIterator<APlayerStart> It(World);It;++It) Hub=It->GetActorLocation();
  FNavLocation HubNav; Navigation->ProjectPointToNavigation(Hub,HubNav,FVector(300,300,400));
  auto Valid=[&](const FVector& At,bool& bGround,bool& bClear,bool& bNav,bool& bReach)
  {
   FHitResult Ground; FNavLocation OnNav;
   bGround=World->LineTraceSingleByChannel(Ground,At,At-FVector(0,0,250),ECC_Visibility,Params) && Ground.ImpactNormal.Z>.7f;
   bClear=!World->OverlapBlockingTestByChannel(At+FVector(0,0,8),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(30.f,80.f),Params);
   bNav=Navigation->ProjectPointToNavigation(At,OnNav,FVector(120,120,250));
   const UNavigationPath* Path=bNav ? UNavigationSystemV1::FindPathToLocationSynchronously(World,OnNav.Location,HubNav.Location) : nullptr;
   bReach=Path && Path->IsValid() && !Path->IsPartial();
   return bGround && bClear && bNav && bReach;
  };
  int32 Bad=0;
  for (const ACrosshairSpawnPoint* Point:Points)
  {
   const FVector At=Point->GetActorLocation();
   bool bGround,bClear,bNav,bReach;
   if (Valid(At,bGround,bClear,bNav,bReach)) continue;
   ++Bad;
   UE_LOG(LogTemp,Warning,TEXT("CROSSHAIR_MATCH_SPAWN_BAD %s '%s' at %s ground=%d clear=%d nav=%d reach=%d"),Map,*Point->Area,*At.ToCompactString(),bGround,bClear,bNav,bReach);
   // Suggest the nearest valid standing spot (used to correct Scripts/setup_match_spawns.py).
   for (float Radius=100.f;Radius<=900.f;Radius+=100.f)
   {
    bool bFound=false;
    for (int32 Angle=0;Angle<360 && !bFound;Angle+=30)
    {
     const FVector Probe=At+FRotator(0,Angle,0).Vector()*Radius;
     FHitResult Floor;
     if (!World->LineTraceSingleByChannel(Floor,Probe+FVector(0,0,150),Probe-FVector(0,0,300),ECC_Visibility,Params)) continue;
     const FVector Stand=Floor.ImpactPoint+FVector(0,0,97);
     bool G,C,N,R;
     if (Valid(Stand,G,C,N,R)) { UE_LOG(LogTemp,Warning,TEXT("CROSSHAIR_MATCH_SPAWN_SUGGEST %s '%s' (%.0f, %.0f) z=%.0f"),Map,*Point->Area,Stand.X,Stand.Y,Floor.ImpactPoint.Z); bFound=true; }
    }
    if (bFound) break;
   }
  }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO %s spawn audit: %d of %d valid"),Map,Points.Num()-Bad,Points.Num());
  if (HasMatchTestFlag(TEXT("CrosshairMatchSpawnAudit")))
  {
   // Report-only placement tuning: '#' cells can stand and path to the hub, '.' are walkable ground outside the play space.
   FBox Area(ForceInit); for (const ACrosshairSpawnPoint* Point:Points) Area+=Point->GetActorLocation();
   Area=Area.ExpandBy(FVector(1500,1500,0));
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_REACH %s x_from=%.0f y_from=%.0f cell=250 (rows descend X, columns ascend Y)"),Map,Area.Max.X,Area.Min.Y);
   for (float X=Area.Max.X;X>=Area.Min.X;X-=250.f)
   {
    FString Line;
    for (float Y=Area.Min.Y;Y<=Area.Max.Y;Y+=250.f)
    {
     FHitResult Floor; bool G,C,N,R;
     if (!World->LineTraceSingleByChannel(Floor,FVector(X,Y,1500),FVector(X,Y,-3500),ECC_Visibility,Params)) { Line+=TEXT(" "); continue; }
     Line+=Valid(Floor.ImpactPoint+FVector(0,0,97),G,C,N,R) ? TEXT("#") : TEXT(".");
    }
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_REACH %s %7.0f %s"),Map,X,*Line);
   }
   return true;
  }
  return Check(Bad==0,TEXT("All spawn points stand on clear ground on the navmesh and connect to the map"));
 };
 // Combat evidence gathered continuously: bots killing bots and bots hurting the player.
 if (Match && Mode)
 {
  for (const FCrosshairKillEntry& Entry:Match->KillFeed) bSawBotKillsBot|=Entry.Killer.Contains(TEXT("(bot)")) && Entry.Victim.Contains(TEXT("(bot)"));
  if (Pawn && Pawn->Health->LastAttacker.IsValid() && Pawn->Health->LastAttacker->IsA<ACrosshairBotController>()) bSawBotHitsPlayer=true;
  for (TActorIterator<ACrosshairCharacter> It(World);It;++It)
   if (const auto* Anim=Cast<UCrosshairLocomotionAnimInstance>(It->GetMesh()->GetAnimInstance()); Anim && It->IsBot() && It->GetVelocity().Size2D()>250.f && Anim->GetMovingWeight()>.8f) bSawBotStepping=true;
 }
 switch (Step)
 {
 case 0:
  if (!Pawn || Match || Elapsed<1) return;
  Options=FCrosshairBotMatchOptions(); Replay->SaveSettings();
  Check(Options.BotCount==7 && Options.ScoreLimit==30 && Options.TeamSize==6 && Options.TeamScoreLimit==75 && Options.TimeLimitMinutes==10,TEXT("COD default match options: 8-player FFA to 30, 6v6 TDM to 75, 10 minutes"));
  if (!Check(Replay->ChangePracticeMap(TEXT("/Game/Crosshair/Maps/L_Practice"),UCrosshairMatchSession::TravelOptions(Options,false)),TEXT("Forced match travel to the Testing map is requested"))) return;
  Next(1); return;
 case 1:
  if (!bSawInvalid) { if (Elapsed>90) Check(false,TEXT("Testing map match rejection observed")); return; }
  if (!Pawn || Match || Elapsed<1) return;
  if (!Check(MapName.Contains(TEXT("L_Practice")) && Pawn->CanAct(),TEXT("Testing map rejects matches (no bots) and returns to practice"))) return;
  // Start the match through the menus, as a player would.
  PC->ShowHome();
  if (!Check(PC->bHomeScreen && PC->GetVisibleMenuRows().Num()==3,TEXT("Home lists Play, Customize and Settings"))) return;
  Next(50); return;
 case 50:
  if (Elapsed<.6) return;
  if (!bCapturedHome) { Capture(TEXT("MenuHome.png")); bCapturedHome=true; }
  if (Elapsed<3) return; // rendered screenshots complete a few frames later
  PC->ActivateMenuRow(PC->HubPlayRow); PC->SetMenuTab(8);
  if (!Check(PC->MenuTab==8 && !PC->bHomeScreen && PC->GetVisibleMenuRows().Last()==PC->GetBotMatchRow()+6,TEXT("Offline match page shows settings and a Start button"))) return;
  Next(51); return;
 case 51:
  if (Elapsed<.6) return;
  Capture(TEXT("MenuMatchSetup.png"));
  if (Elapsed<1.2) return;
  // LAN tab with every setup row (bots on) and a search status: nothing may be drawn over the bottom rows.
  GetGameInstance()->GetSubsystem<UCrosshairReplaySubsystem>()->GetSettings().Lan.Match.bBots=true;
  Session->LanStatus=TEXT("No LAN matches found on this network.");
  PC->SetMenuTab(9); PC->MenuSelection=PC->GetVisibleMenuRows().Last();
  Next(52); return;
 case 52:
  if (Elapsed<.6) return;
  Capture(TEXT("MenuLan.png"));
  if (Elapsed<3) return; // rendered screenshots complete a few frames later
  Session->LanStatus.Reset();
  PC->SetMenuTab(8);
  PC->ActivateMenuRow(PC->GetBotMatchRow()+6);
  Next(2); return;
 case 2:
 {
  if (!Match || !Mode || !MapName.Contains(TEXT("L_Nuketown")) || !Pawn) { if (Elapsed>120) Check(false,TEXT("Nuketown FFA loads")); return; }
  const TArray<ACrosshairCharacter*> All=Characters();
  if (All.Num()<8) { if (Elapsed>60) Check(false,TEXT("FFA spawns player plus seven bots")); return; }
  int32 Bots=0,AtSpawn=0; bool NoTeams=true;
  for (ACrosshairCharacter* Character:All)
  {
   Bots+=Character->IsBot() ? 1 : 0;
   AtSpawn+=Mode->GetLastSpawn(Character->GetController())!=nullptr ? 1 : 0;
   if (const auto* State=Character->GetPlayerState<ACrosshairMatchPlayerState>()) NoTeams&=State->Team==CrosshairMatchRules::NoTeam;
   SpawnedAt.Add(Character->GetController(),Character->GetActorLocation());
  }
  const UNavigationSystemV1* Navigation=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO Nuketown spawn points=%d at-spawn=%d navmesh=%d"),Mode->GetSpawnPoints().Num(),AtSpawn,
   Navigation && Navigation->GetDefaultNavDataInstance() ? 1 : 0);
  if (!Check(All.Num()==8 && Bots==7 && NoTeams,TEXT("FFA lobby is the player plus seven bots, no teams"))) return;
  if (!Check(Mode->GetSpawnPoints().Num()>=12 && AtSpawn==8,TEXT("Everyone starts on Nuketown match spawn points"))) return;
  int32 Dummies=0; for (TActorIterator<ACrosshairDummy> It(World);It;++It) ++Dummies;
  if (!Check(Dummies==0 && Replay->IsMatchRecording(),TEXT("Matches remove practice targets and use the match kill recorder, not practice attempts"))) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO rules team=%d limit=%d remaining=%.1f canact=%d menu=%d dead=%d"),Match->IsTeamMode(),Match->ScoreLimit,Match->GetRemainingSeconds(),Pawn->CanAct(),PC->bMenuOpen,Pawn->Health->bDead);
  if (!Check(!Match->IsTeamMode() && Match->ScoreLimit==30 && Match->GetRemainingSeconds()>0 && Match->GetRemainingSeconds()<=600 && (Pawn->CanAct() || Pawn->Health->bDead),TEXT("FFA rules: 30 kills, 10 minute clock, player can act"))) return;
  Capture(TEXT("MatchFFA.png")); Next(3); return;
 }
 case 3:
 {
  if (Elapsed<1) return;
  ACrosshairCharacter* Bot=nullptr;
  for (ACrosshairCharacter* Candidate:Characters()) if (Candidate->IsBot() && !Candidate->Health->bDead && Candidate->Health->Health>=Candidate->Health->MaxHealth) { Bot=Candidate; break; }
  if (!Bot) return;
  Victim=Bot->GetController();
  const float Applied=Bot->Health->ApplyDamage(60,PC,nullptr,false,TEXT("Test"));
  if (!Check(Applied==60 && Bot->Health->Health<=40.f && !Bot->Health->bDead,TEXT("Damage lowers match health without killing"))) return;
  Next(4); return;
 }
 case 4:
 {
  auto* Bot=Victim.IsValid() ? Cast<ACrosshairCharacter>(Victim->GetPawn()) : nullptr;
  if (!Bot || Bot->Health->bDead) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO regen bot was killed by another bot; regen covered by Crosshair.Match.Rules")); Next(3); return; }
  if (Elapsed<5.5) return;
  if (World->GetTimeSeconds()-Bot->Health->LastDamageAt>5.f && !Check(Bot->Health->Health>40.f,TEXT("Health regenerates after the delay"))) return;
  const int32 KillsBefore=Me ? Me->Kills : 0;
  Bot->Health->ApplyDamage(500,PC,nullptr,true,TEXT("Test"));
  const auto* VictimState=Victim->GetPlayerState<ACrosshairMatchPlayerState>();
  if (!Check(Bot->Health->bDead && Me && Me->Kills==KillsBefore+1 && VictimState && VictimState->Deaths>=1,TEXT("Kill credits the killer and the victim's deaths"))) return;
  if (!Check(Match->KillFeed.Num()>0 && Match->KillFeed.Last().Killer==Me->GetPlayerName() && Match->KillFeed.Last().bHeadshot,TEXT("Kill feed records killer, victim and headshot"))) return;
  Next(5); return;
 }
 case 5:
 {
  if (Elapsed<Mode->RespawnDelay+.3) return;
  auto* Bot=Victim.IsValid() ? Cast<ACrosshairCharacter>(Victim->GetPawn()) : nullptr;
  if (!Bot || Bot->Health->bDead) { if (Elapsed>12) Check(false,TEXT("Victim respawns")); return; }
  float Distance; NearestSpawn(Bot->GetActorLocation(),Distance);
  if (!Check(Distance<400 && Bot->Health->Health==Bot->Health->MaxHealth,TEXT("Victim respawns at full health on a spawn point"))) return;
  Next(6); return;
 }
 case 6:
 {
  int32 Shots=0,Moved=0,BotKills=0;
  for (TActorIterator<ACrosshairBotController> It(World);It;++It)
  {
   Shots+=It->ShotsFired;
   if (const auto* State=It->GetPlayerState<ACrosshairMatchPlayerState>()) BotKills+=State->Kills;
   if (const FVector* Start=SpawnedAt.Find(*It); Start && It->GetPawn() && FVector::Dist2D(*Start,It->GetPawn()->GetActorLocation())>400) ++Moved;
  }
  if ((Shots==0 || Moved<3 || !NavReady() || !bSawBotKillsBot || !bSawBotHitsPlayer || !bSawBotStepping) && Elapsed<120) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO bots shots=%d moved=%d bot-kills=%d after %.0fs"),Shots,Moved,BotKills,Elapsed);
  if (!Check(Shots>0 && Moved>=3,TEXT("Bots roam the map and engage visible enemies"))) return;
  if (!Check(bSawBotKillsBot,TEXT("Bots shoot and kill each other"))) return;
  if (!Check(bSawBotHitsPlayer,TEXT("Bots shoot the player"))) return;
  if (!Check(bSawBotStepping,TEXT("Moving bots play walk/jog locomotion instead of sliding"))) return;
  if (!ValidateSpawns(TEXT("Nuketown"))) return;
  Capture(TEXT("MatchCombat.png")); Next(7); return;
 }
 case 7:
 {
  // Real weapon path: stand a bot in clear view and fire the player's equipped weapon.
  ACrosshairCharacter* Bot=LiveBot(-1);
  if (!Pawn || !Bot || !Pawn->CanAct()) return;
  const FVector Eye=Pawn->GetFirstPersonCameraComponent()->GetComponentLocation();
  FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairMatchTestView),false,Pawn);
  for (int32 Yaw=0;Yaw<360;Yaw+=30)
  {
   const FVector Direction=FRotator(0,Yaw,0).Vector();
   FHitResult Wall,Ground;
   if (World->LineTraceSingleByChannel(Wall,Eye,Eye+Direction*700,ECC_Visibility,Params)) continue;
   const FVector Stand=Pawn->GetActorLocation()+Direction*500;
   if (!World->LineTraceSingleByChannel(Ground,Stand,Stand-FVector(0,0,300),ECC_Visibility,Params)) continue;
   Bot->SetActorLocation(Ground.ImpactPoint+FVector(0,0,96),false,nullptr,ETeleportType::TeleportPhysics);
   PC->SetControlRotation((Bot->GetMesh()->GetBoneLocation(TEXT("spine_03"))-Eye).Rotation());
   Pawn->Inventory->ApplyLoadout(0,1,ECrosshairLethalType::Frag); // sniper: one body shot kills
   Pawn->SetBotInput(true,false);
   if (ACrosshairWeapon* Weapon=Pawn->Inventory->GetCurrent()) Weapon->ResetWeapon();
   ReplaysBefore=Replay->GetReplays().Num();
   // Hold the target still for a deterministic shot.
   if (auto* Brain=Cast<ACrosshairBotController>(Bot->GetController())) { Brain->SetActorTickEnabled(false); Brain->StopMovement(); }
   WorldMark=World->GetTimeSeconds();
   Victim=Bot->GetController(); Next(8); return;
  }
  if (Elapsed>20) Check(false,TEXT("Clear firing lane found"));
  return;
 }
 case 8:
 {
  auto* Bot=Victim.IsValid() ? Cast<ACrosshairCharacter>(Victim->GetPawn()) : nullptr;
  if (!Pawn || !Bot || Pawn->Health->bDead || Bot->Health->bDead)
  {
   // Bots really fight back: if either side died before the test shot, set it up again.
   if (auto* Brain=Cast<ACrosshairBotController>(Victim.Get())) Brain->SetActorTickEnabled(true);
   Next(7); return;
  }
  ACrosshairWeapon* Weapon=Pawn->Inventory->GetCurrent();
  // Wait in game time (rendered frames can be slow) for the sniper draw and scope to settle.
  if (World->GetTimeSeconds()-WorldMark<1.2 || !Weapon || Weapon->IsSwitching() || Pawn->GetAimAlpha()<.95f)
  {
   // Keep the scope held: an engine key flush (focus change while rendering offscreen) releases it.
   Pawn->SetBotInput(true,false);
   PC->SetControlRotation((Bot->GetMesh()->GetBoneLocation(TEXT("spine_03"))-Pawn->GetFirstPersonCameraComponent()->GetComponentLocation()).Rotation());
   if (Elapsed>20)
   {
    UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO sniper wait: world=%.2f weapon=%s switching=%d aim=%.2f canact=%d menu=%d paused=%d lethalbusy=%d reloading=%d aimheld=%d placing=%d"),
     World->GetTimeSeconds()-WorldMark,Weapon && Weapon->Definition ? *Weapon->Definition->DisplayName.ToString() : TEXT("-"),Weapon ? int32(Weapon->IsSwitching()) : -1,Pawn->GetAimAlpha(),
     Pawn->CanAct(),PC->bMenuOpen,World->IsPaused(),Pawn->Lethals->IsBusy(),Weapon ? int32(Weapon->bReloading) : -1,Pawn->IsAimHeld(),Pawn->Placement->bPlacing);
    Check(false,TEXT("Sniper ready to fire"));
   }
   return;
  }
  // Any sniper hit (even a 75% wallbang) is then lethal, so the kill-to-replay path always runs.
  Bot->Health->Health=FMath::Min(Bot->Health->Health,50.f);
  const float Before=Bot->Health->Health;
  Weapon->StartFire(); Weapon->StopFire(); Pawn->SetBotInput(false,false);
  if (auto* Brain=Cast<ACrosshairBotController>(Bot->GetController())) Brain->SetActorTickEnabled(true);
  if (!Check(Bot->Health->Health<Before || Bot->Health->bDead,TEXT("Player weapon fire damages a bot through the posed body hitboxes"))) return;
  if (!Check(Bot->Health->bDead,TEXT("Sniper body shot kills the bot"))) return;
  Next(19); return;
 }
 case 19:
 {
  // The kill is saved to Replays without interrupting play; recording resumes.
  if (Replay->GetReplays().Num()<=ReplaysBefore) { if (Elapsed>25) Check(false,TEXT("Match kill saved to Replays")); return; }
  const FCrosshairReplayEntry& Saved=Replay->GetReplays()[0];
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO saved match kill '%s' map=%s hit=%.1fs"),*Saved.Label,*Saved.Map,Saved.HitSeconds);
  if (!Check(Saved.Map.Contains(TEXT("L_Nuketown")) && Saved.Label.Contains(TEXT(" m")) && !Saved.Label.Contains(TEXT(": ")),TEXT("Match kill is saved to Replays with a kill label"))) return;
  if (!Check(!Replay->IsPlayback() && Replay->IsMatchRecording() && Match && !Match->bMatchOver,TEXT("Saving a kill does not interrupt the match; recording continues"))) return;
  if (!Check(Match->GetStandings().Num()==8,TEXT("Scoreboard lists only the eight players while the replay recorder runs"))) return;
  Next(80); return;
 }
 case 80:
 {
  // Weapons against bots: a still bot 6 m away, back turned so its rifle cannot shield the shot.
  ACrosshairCharacter* Bot=LiveBot(-1);
  if (!Pawn || !Bot || !Pawn->CanAct()) { if (Elapsed>20) Check(false,TEXT("Weapon damage test setup")); return; }
  const FVector Eye=Pawn->GetFirstPersonCameraComponent()->GetComponentLocation();
  FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairDamageLane),false,Pawn);
  for (int32 Yaw=0;Yaw<360;Yaw+=30)
  {
   const FVector Direction=FRotator(0,Yaw,0).Vector();
   FHitResult Wall,Ground;
   if (World->LineTraceSingleByChannel(Wall,Eye,Eye+Direction*800,ECC_Visibility,Params)) continue;
   const FVector Stand=Pawn->GetActorLocation()+Direction*600;
   if (!World->LineTraceSingleByChannel(Ground,Stand,Stand-FVector(0,0,300),ECC_Visibility,Params)) continue;
   if (auto* Brain=Cast<ACrosshairBotController>(Bot->GetController())) { Brain->SetActorTickEnabled(false); Brain->StopMovement(); }
   Bot->SetActorLocationAndRotation(Ground.ImpactPoint+FVector(0,0,96),FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
   Pawn->Inventory->ApplyLoadout(1,2,ECrosshairLethalType::Frag);   // AR primary, SMG secondary
   Pawn->SetBotInput(true,false);
   Victim=Bot->GetController(); WorldMark=World->GetTimeSeconds(); DamageShots=0;
   Next(81); return;
  }
  if (Elapsed>20) Check(false,TEXT("Clear 6 m lane for the weapon damage test"));
  return;
 }
 case 81:
 {
  // Shots: AR to the chest, SMG to the chest, SMG to the head. Each must deal that weapon's match damage.
  auto* Bot=Victim.IsValid() ? Cast<ACrosshairCharacter>(Victim->GetPawn()) : nullptr;
  if (!Pawn || !Bot || Bot->Health->bDead || Pawn->Health->bDead) { if (auto* Brain=Cast<ACrosshairBotController>(Victim.Get())) Brain->SetActorTickEnabled(true); Next(80); return; }
  static const TCHAR* Bones[]={TEXT("spine_03"),TEXT("spine_03"),TEXT("head")};
  // A respawn re-applies the saved class; keep the test loadout (AR primary, SMG secondary).
  if (Pawn->Inventory->PrimaryIndex!=1 || Pawn->Inventory->SecondaryIndex!=2) { Pawn->Inventory->ApplyLoadout(1,2,ECrosshairLethalType::Frag); WorldMark=World->GetTimeSeconds(); return; }
  const int32 WantSlot=DamageShots==0 ? 0 : 1;
  if (Pawn->Inventory->ActiveIndex!=(WantSlot==0 ? Pawn->Inventory->PrimaryIndex : Pawn->Inventory->SecondaryIndex)) { Pawn->SelectWeaponSlot(WantSlot); Pawn->SetBotInput(true,false); WorldMark=World->GetTimeSeconds(); }
  ACrosshairWeapon* Weapon=Pawn->Inventory->GetCurrent();
  const FVector Eye=Pawn->GetFirstPersonCameraComponent()->GetComponentLocation();
  // The head bone pivots at the skull base, which the thicker neck overlaps: aim at the head itself.
  const FVector Point=Bot->GetMesh()->GetBoneLocation(Bones[DamageShots])+FVector(0,0,DamageShots==2 ? 10.f : 0.f);
  PC->SetControlRotation((Point-Eye).Rotation());
  Pawn->SetBotInput(true,false);
  if (World->GetTimeSeconds()-WorldMark<1.0 || !Weapon || !Weapon->Definition || Weapon->IsSwitching() || Weapon->bReloading || Pawn->GetAimAlpha()<.95f) { if (Elapsed>25) Check(false,TEXT("Weapon ready for the damage test")); return; }
  Bot->Health->Health=Bot->Health->MaxHealth; Bot->Health->TotalDamageTaken=0;
  const CrosshairRules::EHitZone Zone=DamageShots==2 ? CrosshairRules::EHitZone::Head : CrosshairRules::EHitZone::Body;
  const float Expected=CrosshairRules::MatchDamage(*Weapon->Definition,FVector::Dist(Eye,Point),Zone);
  Weapon->ResetWeapon(); Weapon->StartFire(); Weapon->StopFire();
  const float Dealt=Bot->Health->TotalDamageTaken;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO %s %s at %.1f m: %.1f damage (expected %.1f), bot health %.0f"),*Weapon->Definition->DisplayName.ToString(),DamageShots==2 ? TEXT("head") : TEXT("chest"),FVector::Dist(Eye,Point)/100.f,Dealt,Expected,Bot->Health->Health);
  const TCHAR* Labels[]={TEXT("AR chest shot deals its match damage (40 up close)"),TEXT("SMG chest shot deals its match damage (35) and does not kill"),TEXT("SMG headshot deals 1.4x (49) and does not kill")};
  if (!Check(FMath::IsNearlyEqual(Dealt,Expected,.5f) && !Bot->Health->bDead && Dealt<100.f,Labels[DamageShots])) return;
  if (++DamageShots<3) { WorldMark=World->GetTimeSeconds(); return; }
  if (auto* Brain=Cast<ACrosshairBotController>(Bot->GetController())) Brain->SetActorTickEnabled(true);
  Pawn->SetBotInput(false,false);
  Next(85); return;
 }
 case 85:
 {
  // Bots look up: hover the player 16 m above and 4 m in front of a bot, under open sky. That is outside the
  // 15 m all-round awareness and steeper than a level 75-degree view cone, so the bot must check upward.
  if (!Pawn || Pawn->Health->bDead) { if (Elapsed>20) Check(false,TEXT("Player alive for the look-up test")); return; }
  FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairLookUp),false);
  for (ACrosshairCharacter* Character:Characters()) Params.AddIgnoredActor(Character);
  for (ACrosshairCharacter* Bot:Characters())
  {
   if (!Bot->IsBot() || Bot->Health->bDead) continue;
   auto* Brain=Cast<ACrosshairBotController>(Bot->GetController()); if (!Brain) continue;
   const FVector Eye=Bot->GetPawnViewLocation();
   const FVector Above=Bot->GetActorLocation()+FRotator(0,Brain->GetControlRotation().Yaw,0).Vector()*400.f+FVector(0,0,1600.f);
   FHitResult Blocked;
   if (World->LineTraceSingleByChannel(Blocked,Eye,Above+FVector(0,0,80),ECC_Visibility,Params) || World->LineTraceSingleByChannel(Blocked,Above,Above+FVector(0,0,300),ECC_Visibility,Params)) continue;
   // Every other bot is an enemy in Free-for-all and the nearest visible one wins, so park them under the floor
   // (out of sight, movement off so they do not fall) for this check.
   ParkedBots.Reset();
   for (TActorIterator<ACrosshairBotController> It(World);It;++It) if (*It!=Brain)
   {
    It->SetActorTickEnabled(false); It->StopMovement();
    if (auto* Frozen=Cast<ACrosshairCharacter>(It->GetPawn()))
    {
     if (Frozen->Inventory->GetCurrent()) Frozen->Inventory->GetCurrent()->StopFire();
     ParkedBots.Add(Frozen,Frozen->GetActorLocation());
     Frozen->GetCharacterMovement()->DisableMovement();
     Frozen->SetActorLocation(Frozen->GetActorLocation()-FVector(0,0,1000),false,nullptr,ETeleportType::TeleportPhysics);
    }
   }
   Brain->SetActorTickEnabled(true); Brain->StopMovement(); Brain->Target=nullptr;
   Bot->SetActorLocation(Bot->GetActorLocation(),false,nullptr,ETeleportType::TeleportPhysics);
   Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
   Pawn->SetActorLocation(Above,false,nullptr,ETeleportType::TeleportPhysics);
   Pawn->GetCharacterMovement()->StopMovementImmediately();
   Pawn->Health->Health=Pawn->Health->MaxHealth; Pawn->Health->TotalDamageTaken=0; Pawn->Health->LastAttacker=nullptr;
   Victim=Brain; WorldMark=World->GetTimeSeconds(); PitchBefore=0; bSawLookUpTarget=false; LookUpBotAt=Bot->GetActorLocation();
   Next(86); return;
  }
  if (Elapsed>20) Check(false,TEXT("A bot under open sky for the look-up test"));
  return;
 }
 case 86:
 {
  auto* Brain=Cast<ACrosshairBotController>(Victim.Get());
  auto* Bot=Brain ? Cast<ACrosshairCharacter>(Brain->GetPawn()) : nullptr;
  if (!Pawn || !Bot || Bot->Health->bDead) { Check(false,TEXT("Look-up test soldiers stay alive")); return; }
  // Hold both in place (the bot still thinks, turns and fires, but cannot roam away) and the player alive.
  if (LookUpBotAt.IsZero()) LookUpBotAt=Bot->GetActorLocation();
  Bot->SetActorLocation(LookUpBotAt); Bot->GetCharacterMovement()->StopMovementImmediately(); Brain->StopMovement();
  Pawn->GetCharacterMovement()->StopMovementImmediately();
  Pawn->Health->Health=Pawn->Health->MaxHealth;
  // Track the steepest aim while the bot is engaging the player. Before the fix the engine levelled bot aim every
  // tick, capping pitch at a degree or two.
  if (Brain->Target==Pawn) { bSawLookUpTarget=true; PitchBefore=FMath::Max(PitchBefore,FRotator::NormalizeAxis(Brain->GetControlRotation().Pitch)); }
  const bool bHit=Pawn->Health->TotalDamageTaken>0 && Pawn->Health->LastAttacker.Get()==Brain;
  const FVector ToPlayer=Pawn->GetActorLocation()-Bot->GetPawnViewLocation();
  const float Elevation=FMath::RadiansToDegrees(FMath::Atan2(ToPlayer.Z,ToPlayer.Size2D()));
  if (!(bSawLookUpTarget && PitchBefore>=45.f && bHit)) { if (World->GetTimeSeconds()-WorldMark>15.0) { UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO look-up: targeted=%d pitch=%.1f elevation=%.1f hit=%d"),bSawLookUpTarget,PitchBefore,Elevation,bHit); Check(false,TEXT("A bot notices a player high above, aims up and hits them")); } return; }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO look-up: bot noticed the player %.0f m away at %.0f degrees elevation after %.2fs, aimed up %.0f degrees, dealt %.0f damage"),ToPlayer.Size()/100.f,Elevation,World->GetTimeSeconds()-WorldMark,PitchBefore,Pawn->Health->TotalDamageTaken);
  if (!Check(true,TEXT("A bot notices a player high above, aims up and hits them"))) return;
  Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
  for (const TPair<TWeakObjectPtr<ACrosshairCharacter>,FVector>& Parked:ParkedBots)
   if (ACrosshairCharacter* Back=Parked.Key.Get()) { Back->SetActorLocation(Parked.Value,false,nullptr,ETeleportType::TeleportPhysics); Back->GetCharacterMovement()->SetMovementMode(MOVE_Walking); }
  ParkedBots.Reset();
  for (TActorIterator<ACrosshairBotController> It(World);It;++It) It->SetActorTickEnabled(true);
  Next(90); return;
 }
 case 90: case 94:
 {
  // Killcam: an enemy bot 6 m in front of the player aims at them for 2 s, then kills them (enemy damage
  // through the match rules, as its shot would). The killcam must then show the player's stand-in in its sights.
  if (!Pawn || Pawn->Health->bDead || !PC->Killcam || PC->Killcam->IsPlaying()) { if (Elapsed>20) Check(false,TEXT("Player alive for the killcam test")); return; }
  if (Elapsed<1.0) return;   // a few frames recorded on the fresh spawn
  ACrosshairCharacter* Shooter=KillcamShooter.Get();
  if (!Shooter || Shooter->Health->bDead)
  {
   KillcamShooter.Reset();
   const FVector Eye=Pawn->GetFirstPersonCameraComponent()->GetComponentLocation();
   FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairKillcamLane),false,Pawn);
   for (ACrosshairCharacter* Bot:Characters())
   {
    if (!Bot->IsBot() || Bot->Health->bDead || !Bot->Inventory->GetCurrent() || !Mode->CanDamage(Bot->GetController(),PC)) continue;
    Params.AddIgnoredActor(Bot);
    for (int32 Yaw=0;Yaw<360 && !KillcamShooter.IsValid();Yaw+=30)
    {
     const FVector Direction=FRotator(0,Yaw,0).Vector();
     FHitResult Wall,Ground;
     if (World->LineTraceSingleByChannel(Wall,Eye,Eye+Direction*700,ECC_Visibility,Params)) continue;
     const FVector Stand=Pawn->GetActorLocation()+Direction*600;
     if (!World->LineTraceSingleByChannel(Ground,Stand,Stand-FVector(0,0,300),ECC_Visibility,Params)) continue;
     if (auto* Brain=Cast<ACrosshairBotController>(Bot->GetController())) { Brain->SetActorTickEnabled(false); Brain->StopMovement(); }
     Bot->SetActorLocationAndRotation(Ground.ImpactPoint+FVector(0,0,96),FRotator(0,Yaw+180,0),false,nullptr,ETeleportType::TeleportPhysics);
     Bot->GetCharacterMovement()->StopMovementImmediately();
     PC->SetControlRotation(FRotator(0,Yaw,0));
     KillcamShooter=Bot; KillcamStagedAt=FPlatformTime::Seconds();
    }
    if (KillcamShooter.IsValid()) return;
   }
   if (Elapsed>20) Check(false,TEXT("An enemy bot can be placed to kill the player for the killcam test"));
   return;
  }
  // Hold the aim (the bot's brain is paused) while the killcam records it.
  Shooter->GetController()->SetControlRotation((Pawn->GetFirstPersonCameraComponent()->GetComponentLocation()-Shooter->GetFirstPersonCameraComponent()->GetComponentLocation()).Rotation());
  Shooter->GetCharacterMovement()->StopMovementImmediately(); Pawn->GetCharacterMovement()->StopMovementImmediately();
  if (FPlatformTime::Seconds()-KillcamStagedAt<2.0) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO killcam facing: player actor yaw %.0f, body yaw %.0f, view yaw %.0f, toward the bot %.0f"),Pawn->GetActorRotation().Yaw,Pawn->GetMesh()->GetComponentRotation().Yaw,PC->GetControlRotation().Yaw,(Shooter->GetActorLocation()-Pawn->GetActorLocation()).Rotation().Yaw);
  if (!Check(Pawn->Health->ApplyDamage(1000.f,Shooter->GetController(),Shooter->Inventory->GetCurrent(),false,TEXT("Assault Rifle"))>0,TEXT("The staged bot kills the player"))) return;
  Victim=Shooter->GetController(); KillcamVictim=Pawn; WorldMark=World->GetTimeSeconds();
  if (auto* Brain=Cast<ACrosshairBotController>(Shooter->GetController())) Brain->SetActorTickEnabled(true);
  KillcamShooter.Reset();
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO killcam: %s killed the player from 6 m (%s)"),*Shooter->GetPlayerState()->GetPlayerName(),Step==90 ? TEXT("will skip") : TEXT("will watch to the end"));
  Next(Step+1); return;
 }
 case 91:
 {
  if (!PC->Killcam->IsPlaying()) { if (World->GetTimeSeconds()-WorldMark>4.0) Check(false,TEXT("The killcam starts after the player is killed")); return; }
  const auto* KillerState=Victim.IsValid() ? Victim->PlayerState.Get() : nullptr;
  int32 Ghosts=0; for (TActorIterator<ACrosshairKillcamGhost> It(World);It;++It) ++Ghosts;
  bool bLiveHidden=true; for (ACrosshairCharacter* Character:Characters()) bLiveHidden&=PC->HiddenActors.Contains(Character);
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO killcam started %.2fs after the death: killer %s, weapon '%s', %d stand-ins, %d frames recorded"),World->GetTimeSeconds()-WorldMark,*PC->Killcam->KillerName,*PC->Killcam->WeaponName,Ghosts,PC->Killcam->GetRecordedFrames());
for (TActorIterator<ACrosshairKillcamGhost> It(World);It;++It) if (KillcamVictim.IsValid() && FVector::Dist2D(It->GetActorLocation(),KillcamVictim->GetActorLocation())<150.f)   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO killcam facing: the player's stand-in actor yaw %.0f, body yaw %.0f"),It->GetActorRotation().Yaw,It->Body->GetComponentRotation().Yaw);
  if (!Check(KillerState && PC->Killcam->KillerName==KillerState->GetPlayerName() && PC->Killcam->WeaponName==TEXT("Assault Rifle"),TEXT("The killcam names the killer and the weapon"))) return;
  if (!Check(Cast<ACameraActor>(PC->GetViewTarget())!=nullptr && Ghosts>=2 && bLiveHidden,TEXT("The killcam views from the killer on stand-in soldiers, with the live soldiers hidden"))) return;
  // Where the live soldiers are now: the match must carry on while this player watches.
  KillcamLiveStart.Reset();
  for (ACrosshairCharacter* Character:Characters()) if (Character!=KillcamVictim.Get() && !Character->Health->bDead) KillcamLiveStart.Add(Character,Character->GetActorLocation());
  KillcamClockStart=World->GetTimeSeconds();
  Next(92); return;
 }
 case 92:
 {
  if (Elapsed>.6 && Elapsed<2.0) Capture(TEXT("MatchKillcam.png"));   // mid-killcam, well before the skip
  // Past the old 3 s respawn: still dead, the respawn waits for the killcam.
  if (World->GetTimeSeconds()-WorldMark<4.5) return;
  if (!Check(Pawn==KillcamVictim.Get() && Pawn->Health->bDead && PC->Killcam->IsPlaying(),TEXT("The respawn waits for the killcam (still down 4.5 s after the death)"))) return;
  {
   int32 Moved=0,Tracked=0;
   for (const auto& Entry:KillcamLiveStart)
    if (Entry.Key.IsValid() && !Entry.Key->Health->bDead) { ++Tracked; if (FVector::Dist2D(Entry.Key->GetActorLocation(),Entry.Value)>100.f) ++Moved; }
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO during the killcam: %d of %d live soldiers moved over %.1fs, kill feed %d, match over %d"),Moved,Tracked,World->GetTimeSeconds()-KillcamClockStart,Match ? Match->KillFeed.Num() : -1,Match && Match->bMatchOver ? 1 : 0);
   if (!Check(Moved>=1 && World->GetTimeSeconds()-KillcamClockStart>2.0 && Match && !Match->bMatchOver && !World->IsPaused(),TEXT("While the killcam plays the match keeps running: soldiers keep moving and nothing pauses"))) return;
  }
  Key(EKeys::F,IE_Pressed); Key(EKeys::F,IE_Released);
  if (!Check(!PC->Killcam->IsPlaying() && PC->GetViewTarget()==Pawn,TEXT("F skips the killcam and returns the view"))) return;
  Next(93); return;
 }
 case 93: case 95:
 {
  // Near the end of the watched killcam (the moments just before the death), on the stand-ins.
  if (Step==95 && PC->Killcam->IsPlaying()) { const double Into=World->GetTimeSeconds()-WorldMark; if (Into>5.8 && Into<6.3) Capture(TEXT("MatchKillcamStandIns.png")); }
  // The recorded death ragdolls the player's stand-in: it may only fall onto the map, never block or catch live shots.
  if (Step==95 && PC->Killcam->IsPlaying())
   for (TActorIterator<ACrosshairKillcamGhost> It(World);It;++It)
    if (It->Body->IsSimulatingPhysics())
    {
     const UPrimitiveComponent* Body=It->Body;
     const bool bSafe=Body->GetCollisionEnabled()==ECollisionEnabled::PhysicsOnly && Body->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Ignore
      && Body->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Ignore && Body->GetCollisionResponseToChannel(ECC_WorldStatic)==ECR_Block;
     if (!bSawRagdollStandIn) UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO killcam ragdoll stand-in: collision %d, pawn %d, visibility %d"),int32(Body->GetCollisionEnabled()),int32(Body->GetCollisionResponseToChannel(ECC_Pawn)),int32(Body->GetCollisionResponseToChannel(ECC_Visibility)));
     bSawRagdollStandIn=true; bRagdollStandInSafe&=bSafe;
    }
  if (!Pawn || Pawn==KillcamVictim.Get() || Pawn->Health->bDead) { if (Elapsed>12) Check(false,TEXT("The player respawns after the killcam")); return; }
  const double Down=World->GetTimeSeconds()-WorldMark;
  bool bShown=true; for (ACrosshairCharacter* Character:Characters()) bShown&=!PC->HiddenActors.Contains(Character);
  int32 Ghosts=0; for (TActorIterator<ACrosshairKillcamGhost> It(World);It;++It) ++Ghosts;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO killcam: respawned %.2fs after the death (%s)"),Down,Step==93 ? TEXT("skipped") : TEXT("watched to the end"));
  if (!Check(bShown && Ghosts==0 && !PC->Killcam->IsPlaying(),TEXT("After the killcam the live soldiers show again and the stand-ins are gone"))) return;
  // Skipped: respawn as soon as allowed. Watched: about 1.2 s + 5 s replay + 0.4 s, before the host's 10 s timeout.
  if (Step==93) { if (!Check(Down<6.0,TEXT("Skipping the killcam respawns the player straight away"))) return; Next(94); return; }
  if (!Check(Down>6.0 && Down<9.5,TEXT("Watching the whole killcam respawns the player when it ends"))) return;
  if (!Check(bSawRagdollStandIn && bRagdollStandInSafe,TEXT("A killcam ragdoll stand-in never blocks live soldiers or shots"))) return;
  Next(9); return;
 }
 case 9:
 {
  if (Elapsed<1) return;
  ACrosshairCharacter* Bot=LiveBot(-1); if (!Bot || !Me) return;
  Me->Kills=Match->ScoreLimit-1;
  Bot->Health->ApplyDamage(500,PC,nullptr,false,TEXT("Test"));
  if (!Check(Match->bMatchOver && Match->Result.Contains(Me->GetPlayerName()) && (!Pawn || !Pawn->CanAct()),TEXT("Reaching the FFA kill limit ends the match with the winner"))) return;
  Next(10); return;
 }
 case 10:
  if (Elapsed<1.5) return;
  Capture(TEXT("MatchResults.png"));
  if (Elapsed<2.5) return;
  Key(EKeys::Enter,IE_Pressed); Key(EKeys::Enter,IE_Released);
  Next(11); return;
 case 11:
  if (Match || !Pawn || !MapName.Contains(TEXT("L_Practice"))) { if (Elapsed>90) Check(false,TEXT("Leaving the match returns to practice")); return; }
  if (!Check(Pawn->CanAct() || PC->bHomeScreen,TEXT("Results screen leaves to the practice map"))) return;
  {
   // Watch the saved match kill from the practice side.
   const int32 Clip=Replay->GetReplays().IndexOfByPredicate([](const FCrosshairReplayEntry& Entry){ return !Entry.Label.IsEmpty(); });
   if (!Check(Clip!=INDEX_NONE,TEXT("Match kill is listed in Replays after the match"))) return;
   if (!Check(PC->GetMenuRows()[PC->GetFirstReplayRow()+Clip].Contains(Replay->GetReplays()[Clip].Label),TEXT("Replays tab shows the kill label"))) return;
   Replay->PlaySaved(Clip);
  }
  Next(40); return;
 case 40:
 {
  const auto* Viewed=Cast<ACrosshairCharacter>(PC ? PC->GetViewTarget() : nullptr);
  if (!Replay->IsPlayback() || !Viewed || !Viewed->bReplayFocus) { if (Elapsed>60) Check(false,TEXT("Match replay plays")); return; }
  if (Elapsed<1.5) return;
  if (!Check(!Viewed->UsesWorldPresentation() && Characters().Num()>1,TEXT("Match replay follows the player in first person with the bots present"))) return;
  Capture(TEXT("MatchReplay.png"));
  Next(41); return;
 }
 case 41:
  if (Replay->IsPlayback() || Match || !Pawn || !MapName.Contains(TEXT("L_Practice"))) { if (Elapsed>60) Check(false,TEXT("Match replay returns to practice")); return; }
  Options.Mode=ECrosshairMatchMode::TeamDeathmatch; Options.Map=ECrosshairMatchMap::Grid; Replay->SaveSettings();
  if (!Check(Session->StartOfflineMatch(),TEXT("Offline TDM travel to Grid starts"))) return;
  SpawnedAt.Reset(); Next(12); return;
 case 12:
 {
  if (!Match || !Mode || !MapName.Contains(TEXT("L_Grid")) || !Pawn) { if (Elapsed>180) Check(false,TEXT("Grid TDM loads")); return; }
  const TArray<ACrosshairCharacter*> All=Characters();
  if (All.Num()<12) { if (Elapsed>60) Check(false,TEXT("TDM spawns twelve players")); return; }
  int32 Alpha=0,Bravo=0,OnTeamStart=0;
  for (ACrosshairCharacter* Character:All)
  {
   const auto* State=Character->GetPlayerState<ACrosshairMatchPlayerState>(); if (!State) continue;
   Alpha+=State->Team==CrosshairMatchRules::Alpha ? 1 : 0; Bravo+=State->Team==CrosshairMatchRules::Bravo ? 1 : 0;
   const ACrosshairSpawnPoint* Point=Mode->GetLastSpawn(Character->GetController());
   OnTeamStart+=Point && uint8(Point->InitialTeam)==State->Team ? 1 : 0;
  }
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO Grid spawn points=%d team-start=%d"),Mode->GetSpawnPoints().Num(),OnTeamStart);
  if (HasMatchTestFlag(TEXT("CrosshairMatchSpawnAudit")))
  {
   if (!NavReady() && Elapsed<120) return;
   ValidateSpawns(TEXT("Grid"));
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_AUDIT_DONE")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
  }
  if (!Check(Alpha==6 && Bravo==6 && Me && Me->Team==CrosshairMatchRules::Alpha,TEXT("TDM is 6v6 with the player on Alpha"))) return;
  if (!Check(OnTeamStart==12,TEXT("Each team starts in its own TDM start area"))) return;
  if (!Check(Match->IsTeamMode() && Match->ScoreLimit==75,TEXT("TDM score limit 75"))) return;
  Capture(TEXT("MatchTDM.png"));
  ACrosshairCharacter* Friend=LiveBot(CrosshairMatchRules::Alpha); ACrosshairCharacter* Foe=LiveBot(CrosshairMatchRules::Bravo);
  if (!Check(Friend && Friend->Health->ApplyDamage(50,PC,nullptr,false,TEXT("Test"))==0,TEXT("TDM friendly fire is off"))) return;
  if (!Check(Foe && Foe->Health->ApplyDamage(500,PC,nullptr,false,TEXT("Test"))>0 && Match->AlphaScore==1 && Match->BravoScore==0,TEXT("Enemy kill scores for the player's team"))) return;
  Next(20); return;
 }
 case 20:
 {
  // Difficulty duel: one Bravo bot with an AR against a passive, durable target 12 m away on open snow.
  if (Elapsed<1) return;
  ACrosshairCharacter* ShooterPawn=LiveBot(CrosshairMatchRules::Bravo); if (!ShooterPawn) return;
  auto* Shooter=Cast<ACrosshairBotController>(ShooterPawn->GetController());
  for (TActorIterator<ACrosshairBotController> It(World);It;++It)
   if (*It!=Shooter)
   {
    It->SetActorTickEnabled(false); It->StopMovement();
    if (auto* Frozen=Cast<ACrosshairCharacter>(It->GetPawn())) if (Frozen->Inventory->GetCurrent()) Frozen->Inventory->GetCurrent()->StopFire();
   }
  Pawn->SetActorLocation(FVector(-10000,9000,120),false,nullptr,ETeleportType::TeleportPhysics);
  FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Target=World->SpawnActor<ACrosshairCharacter>(Mode->DefaultPawnClass,FVector(14000,-3000,120),FRotator::ZeroRotator,Params);
  auto* TargetBrain=World->SpawnActor<AAIController>(AAIController::StaticClass(),Params);
  if (!Check(Target && TargetBrain,TEXT("Duel target spawns"))) return;
  TargetBrain->Possess(Target);
  Target->Health->MaxHealth=Target->Health->Health=100000.f;
  ShooterPawn->Inventory->ApplyLoadout(1,0,ECrosshairLethalType::Frag); // assault rifle for both runs
  DuelShooter=Shooter; DuelTarget=Target; DuelTargetController=TargetBrain;
  EasyFirst=99; EasyDamage=0; EasyShots=0;
  Next(21); return;
 }
 case 21: case 22: case 23: case 24:
 {
  auto* Shooter=DuelShooter.Get(); auto* Target=DuelTarget.Get();
  auto* ShooterPawn=Shooter ? Cast<ACrosshairCharacter>(Shooter->GetPawn()) : nullptr;
  if (!Shooter || !Target || !ShooterPawn || ShooterPawn->Health->bDead) { Check(false,TEXT("Duel participants stay alive")); return; }
  auto* Difficulty=GetGameInstance()->GetSubsystem<UCrosshairBotMatch>();
  if (Step==21 || Step==23)
  {
   // Start a 6 s run: shooter 12 m from the target, facing 60 degrees away so it must notice, turn and aim.
   Difficulty->SetDifficulty(Step==21 ? ECrosshairBotDifficulty::Easy : ECrosshairBotDifficulty::Veteran);
   ShooterPawn->SetActorLocation(FVector(14000,-500,120),false,nullptr,ETeleportType::TeleportPhysics);
   Shooter->SetControlRotation(FRotator(0,-30,0)); Shooter->StopMovement(); Shooter->Target=nullptr;
   if (ShooterPawn->Inventory->GetCurrent()) ShooterPawn->Inventory->GetCurrent()->ResetWeapon();
   // 12 m: inside the bots' all-round awareness, so roaming/facing cannot hide the target.
   Target->SetActorLocation(FVector(14000,-1700,120),false,nullptr,ETeleportType::TeleportPhysics);
   Target->Health->TotalDamageTaken=0; Target->Health->Health=Target->Health->MaxHealth;
   RunStart=World->GetTimeSeconds(); FirstHit=-1; RunShotsBefore=Shooter->ShotsFired;
   Next(Step+1); return;
  }
  if (FirstHit<0 && Target->Health->TotalDamageTaken>0) FirstHit=World->GetTimeSeconds()-RunStart;
  if (World->GetTimeSeconds()-RunStart<6.0) return;
  const ECrosshairBotDifficulty Expected=Step==22 ? ECrosshairBotDifficulty::Easy : ECrosshairBotDifficulty::Veteran;
  if (!Check(FMath::IsNearlyEqual(Shooter->Tuning.ReactionSeconds,UCrosshairBotMatch::TuningFor(Expected).ReactionSeconds) && FMath::IsNearlyEqual(Shooter->Tuning.AimErrorDegrees,UCrosshairBotMatch::TuningFor(Expected).AimErrorDegrees),
   TEXT("Changing difficulty updates an active bot's live tuning"))) return;
  const double First=FirstHit<0 ? 99.0 : FirstHit; const float Damage=Target->Health->TotalDamageTaken; const int32 Shots=Shooter->ShotsFired-RunShotsBefore;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO duel %s: first hit %.2fs, damage %.0f, shots %d"),*UCrosshairBotMatch::DifficultyName(Expected),First,Damage,Shots);
  if (const ACrosshairWeapon* Gun=ShooterPawn->Inventory->GetCurrent())
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO duel weapon: %s ammo=%d reloading=%d aim=%.2f"),Gun->Definition ? *Gun->Definition->DisplayName.ToString() : TEXT("-"),Gun->Ammo,int32(Gun->bReloading),ShooterPawn->GetAimAlpha());
  {
   // Diagnostics: what the shooter is engaging and what its line of fire meets.
   const FVector Eye=ShooterPawn->GetPawnViewLocation();
   const FVector Chest=Target->GetMesh()->GetBoneLocation(TEXT("spine_03"));
   FHitResult Probe; FCollisionQueryParams ProbeParams(SCENE_QUERY_STAT(CrosshairDuelProbe),true,ShooterPawn);
   World->LineTraceSingleByChannel(Probe,Eye,Eye+Shooter->GetControlRotation().Vector()*5000,ECC_Visibility,ProbeParams);
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO duel aim: target=%s aimErrDeg=%.1f fireTraceHit=%s comp=%s bone=%s targetBody=%s collision=%d"),
    *GetNameSafe(Shooter->Target),FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Shooter->GetControlRotation().Vector(),(Chest-Eye).GetSafeNormal()),-1.f,1.f))),
    *GetNameSafe(Probe.GetActor()),*GetNameSafe(Probe.GetComponent()),*Probe.BoneName.ToString(),*GetNameSafe(Target->GetMesh()->GetSkeletalMeshAsset()),int32(Target->GetMesh()->GetCollisionEnabled()));
   const ACrosshairCharacter* Engaged=Shooter->Target;
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO duel actors: duelTarget=%s at %s; engaged at %s controller=%s dead=%d; shooter at %s; player=%s at %s"),
    *Target->GetName(),*Target->GetActorLocation().ToCompactString(),Engaged ? *Engaged->GetActorLocation().ToCompactString() : TEXT("-"),Engaged ? *GetNameSafe(Engaged->GetController()) : TEXT("-"),
    Engaged ? int32(Engaged->Health->bDead) : -1,*ShooterPawn->GetActorLocation().ToCompactString(),*GetNameSafe(Pawn),Pawn ? *Pawn->GetActorLocation().ToCompactString() : TEXT("-"));
  }
  if (Step==22) { EasyFirst=First; EasyDamage=Damage; EasyShots=Shots; Next(23); return; }
  if (!Check(Shots>0 && Damage>0,TEXT("Veteran bot shoots and hits the target"))) return;
  if (!Check(First<EasyFirst && Damage>EasyDamage,TEXT("Veteran bots react faster and land more damage than Easy bots"))) return;
  // Restore the match.
  for (TActorIterator<ACrosshairBotController> It(World);It;++It) It->SetActorTickEnabled(true);
  if (DuelTargetController.IsValid()) DuelTargetController->UnPossess();
  Target->Destroy(); if (DuelTargetController.IsValid()) DuelTargetController->Destroy();
  Difficulty->SetDifficulty(ECrosshairBotDifficulty::Regular);
  Next(13); return;
 }
 case 13:
  if (Elapsed<2 || (!NavReady() && Elapsed<90)) return;
  if (!ValidateSpawns(TEXT("Grid"))) return;
  Key(EKeys::Tab,IE_Pressed);
  if (!Check(PC->bScoreboardHeld,TEXT("Holding Tab shows the scoreboard"))) return;
  Capture(TEXT("MatchScoreboard.png"));
  Next(14); return;
 case 14:
  if (Elapsed<1) return;
  Key(EKeys::Tab,IE_Released);
  PC->ToggleMenu();
  if (!Check(!PC->bScoreboardHeld && PC->bMenuOpen && World->IsPaused(),TEXT("Offline match pauses behind the menu"))) return;
  PC->SetMenuTab(0);
  if (!Check(PC->GetVisibleMenuRows().Contains(PC->GetHomeRow()) && !PC->GetVisibleMenuRows().Contains(9) && !PC->GetVisibleMenuRows().Contains(PC->MapRow),TEXT("Match menu offers Leave match and hides practice tools"))) return;
  PC->ActivateMenuRow(PC->GetHomeRow());
  Next(15); return;
 case 15:
  if (Match || !Pawn || !MapName.Contains(TEXT("L_Practice"))) { if (Elapsed>90) Check(false,TEXT("Leave match returns to practice")); return; }
  if (!Check(!World->IsPaused(),TEXT("Leaving a paused match unpauses"))) return;
  Options.Mode=ECrosshairMatchMode::KillConfirmed; Options.Map=ECrosshairMatchMap::Nuketown; Options.TeamSize=6; Replay->SaveSettings();
  if (!Check(Session->StartOfflineMatch(),TEXT("Offline Kill Confirmed travel to Nuketown starts"))) return;
  Next(60); return;
 case 60: case 61: case 62: case 66:
 {
  if (!Match || !Mode || !MapName.Contains(TEXT("L_Nuketown")) || !Pawn) { if (Elapsed>180) Check(false,TEXT("Nuketown Kill Confirmed loads")); return; }
  if (Characters().Num()<12) { if (Elapsed>60) Check(false,TEXT("Kill Confirmed spawns twelve players")); return; }
  auto FindTag=[&](uint8 Team)->ACrosshairDogTag* { for (TActorIterator<ACrosshairDogTag> It(World);It;++It) if (It->VictimTeam==Team) return *It; return nullptr; };
  // The spawn point farthest from every living soldier, so nobody else walks over the test tag.
  auto Isolated=[&]()
  {
   FVector Best=FVector::ZeroVector; float BestGap=-1.f;
   for (const ACrosshairSpawnPoint* Point:Mode->GetSpawnPoints())
   {
    float Gap=FLT_MAX;
    for (const ACrosshairCharacter* Other:Characters()) if (!Other->Health->bDead) Gap=FMath::Min(Gap,float(FVector::Dist(Other->GetActorLocation(),Point->GetActorLocation())));
    if (Gap>BestGap) { BestGap=Gap; Best=Point->GetActorLocation(); }
   }
   return Best;
  };
  // Kill Victim at an isolated spot with Killer's credit, then stand the player on the dropped tag.
  auto DropAndWalkOver=[&](ACrosshairCharacter* Dying,AController* Killer,uint8 TagTeam,bool bWalkOver=true)->bool
  {
   if (!Dying || !Killer) return Check(false,TEXT("Kill Confirmed test soldiers are alive"));
   Dying->SetActorLocation(Isolated(),false,nullptr,ETeleportType::TeleportPhysics);
   const int32 Alpha=Match->AlphaScore,Bravo=Match->BravoScore;
   if (!Check(Dying->Health->ApplyDamage(500,Killer,nullptr,false,TEXT("Test"))>0 && Dying->Health->bDead,TEXT("Kill Confirmed test kill lands"))) return false;
   if (!Check(Match->AlphaScore==Alpha && Match->BravoScore==Bravo,TEXT("A Kill Confirmed kill does not score until its tag is collected"))) return false;
   ACrosshairDogTag* Tag=FindTag(TagTeam);
   if (!Check(Tag!=nullptr,TEXT("The kill drops the victim's dog tag"))) return false;
   if (bWalkOver) Pawn->SetActorLocation(Tag->GetActorLocation()+FVector(0,0,55),false,nullptr,ETeleportType::TeleportPhysics);
   return true;
  };
  if (Step==66)
  {
   // Rendered check of the tag itself: stand a few metres back and look at it before collecting.
   ACrosshairDogTag* Tag=FindTag(CrosshairMatchRules::Bravo);
   if (!Check(Tag!=nullptr,TEXT("The dropped tag waits to be collected"))) return;
   if (Elapsed<.1)
   {
    // A spot about 3 m away on open ground with a clear view of the tag.
    FCollisionQueryParams Params(SCENE_QUERY_STAT(CrosshairTagView),false);
    for (ACrosshairCharacter* Character:Characters()) Params.AddIgnoredActor(Character);
    Params.AddIgnoredActor(Tag);
    for (int32 Yaw=0;Yaw<360;Yaw+=45)
    {
     const FVector Probe=Tag->GetActorLocation()+FRotator(0,Yaw,0).Vector()*300.f;
     FHitResult Floor,Blocked;
     if (!World->LineTraceSingleByChannel(Floor,Probe+FVector(0,0,200),Probe-FVector(0,0,300),ECC_Visibility,Params)) continue;
     const FVector Stand=Floor.ImpactPoint+FVector(0,0,97);
     if (World->LineTraceSingleByChannel(Blocked,Stand+FVector(0,0,60),Tag->GetActorLocation(),ECC_Visibility,Params)) continue;
     Pawn->SetActorLocation(Stand,false,nullptr,ETeleportType::TeleportPhysics);
     break;
    }
   }
   PC->SetControlRotation((Tag->GetActorLocation()-Pawn->GetPawnViewLocation()).Rotation());
   if (Elapsed<1.5) return;
   if (!Check(Tag->GetShownForTeam()==CrosshairMatchRules::Alpha,TEXT("The tag is coloured for the viewer's team (gold: an enemy tag to confirm)"))) return;
   // Capture well before walking over it, so the last screenshot is not taken mid-pickup.
   if (Elapsed<2.2) Capture(TEXT("MatchDogTag.png"));
   if (Elapsed<3.5) return;
   Pawn->SetActorLocation(Tag->GetActorLocation()+FVector(0,0,55),false,nullptr,ETeleportType::TeleportPhysics);
   Next(61); return;
  }
  if (Step==60)
  {
   if (!Check(Match->IsKillConfirmed() && Match->IsTeamMode() && Match->ScoreLimit==65 && !Match->bInLobby && Me && Me->Team==CrosshairMatchRules::Alpha,TEXT("Offline Kill Confirmed: 6v6 to 65, no lobby, player on Alpha"))) return;
   // Hold the bots still so only the test collects these tags.
   for (TActorIterator<ACrosshairBotController> It(World);It;++It)
   {
    It->SetActorTickEnabled(false); It->StopMovement();
    if (auto* Frozen=Cast<ACrosshairCharacter>(It->GetPawn())) if (Frozen->Inventory->GetCurrent()) Frozen->Inventory->GetCurrent()->StopFire();
   }
   const int32 Kills=Me->Kills;
   if (!DropAndWalkOver(LiveBot(CrosshairMatchRules::Bravo),PC,CrosshairMatchRules::Bravo,false)) return;
   if (!Check(Me->Kills==Kills+1,TEXT("The killer is still credited with the kill"))) return;
   Next(66); return;
  }
  if (Step==61)
  {
   if (FindTag(CrosshairMatchRules::Bravo)) { if (Elapsed>5) Check(false,TEXT("Walking over an enemy tag collects it")); return; }
   if (!Check(Match->AlphaScore==1 && Match->BravoScore==0 && Me->Confirms==1 && PC->Notice.Contains(TEXT("CONFIRMED")),TEXT("Collecting an enemy tag confirms the kill: team +1"))) return;
   Capture(TEXT("MatchKillConfirmed.png"));
   // A teammate killed by an enemy: recovering their tag denies Bravo the point.
   ACrosshairCharacter* Killer=LiveBot(CrosshairMatchRules::Bravo);
   if (!DropAndWalkOver(LiveBot(CrosshairMatchRules::Alpha),Killer ? Killer->GetController() : nullptr,CrosshairMatchRules::Alpha)) return;
   Next(62); return;
  }
  if (FindTag(CrosshairMatchRules::Alpha)) { if (Elapsed>5) Check(false,TEXT("Walking over a teammate's tag collects it")); return; }
  if (!Check(Match->AlphaScore==1 && Match->BravoScore==0 && Me->Denies==1 && PC->Notice.Contains(TEXT("DENIED")),TEXT("Recovering a teammate's tag denies the kill: no score"))) return;
  for (TActorIterator<ACrosshairBotController> It(World);It;++It) It->SetActorTickEnabled(true);
  Next(63); return;
 }
 case 63:
 {
  // Bots fight on their own: their kills drop tags, and they go and collect them.
  int32 BotConfirms=0,BotDenies=0;
  for (TActorIterator<ACrosshairBotController> It(World);It;++It) if (const auto* State=It->GetPlayerState<ACrosshairMatchPlayerState>()) { BotConfirms+=State->Confirms; BotDenies+=State->Denies; }
  if (BotConfirms+BotDenies==0) { if (Elapsed>150) Check(false,TEXT("Bots collect dog tags")); return; }
  // Team score is exactly the tags its members confirmed (kills alone never score).
  int32 Confirmed[3]={0,0,0};
  for (const ACrosshairMatchPlayerState* Player:Match->GetStandings()) Confirmed[FMath::Min<uint8>(Player->Team,2)]+=Player->Confirms;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO bots confirmed %d and denied %d tags after %.0fs; score Alpha %d Bravo %d"),BotConfirms,BotDenies,Elapsed,Match->AlphaScore,Match->BravoScore);
  if (!Check(Match->AlphaScore==Confirmed[CrosshairMatchRules::Alpha] && Match->BravoScore==Confirmed[CrosshairMatchRules::Bravo],TEXT("Bots collect dog tags, and each team's score equals its confirmed tags"))) return;
  Key(EKeys::Tab,IE_Pressed); Capture(TEXT("MatchKillConfirmedScoreboard.png"));
  Next(64); return;
 }
 case 64:
  if (Elapsed<1.5) return;
  Key(EKeys::Tab,IE_Released);
  Session->LeaveMatch(); Next(65); return;
 case 65:
 {
  if (Match || !Pawn || !MapName.Contains(TEXT("L_Practice"))) { if (Elapsed>90) Check(false,TEXT("Leaving Kill Confirmed returns to practice")); return; }
  // Host a Team Deathmatch LAN match on a random map: it opens in the lobby.
  FCrosshairLanOptions& Lan=Replay->GetSettings().Lan;
  Lan.Match.Mode=ECrosshairMatchMode::TeamDeathmatch; Lan.Match.Map=ECrosshairMatchMap::Random; Lan.Match.bBots=true; Lan.Match.TeamSize=2; Lan.MaxPlayers=4;
  Replay->SaveSettings();
  if (!Check(Session->HostLanMatch(),TEXT("LAN host session creation starts"))) return;
  Next(16); return;
 }
 case 16:
 {
  if (!Match || !Mode || !PC || World->GetNetMode()!=NM_ListenServer || !PC->bLobbyScreen) { if (Elapsed>120) Check(false,Session->LanStatus.IsEmpty() ? TEXT("LAN host opens a listen server") : *Session->LanStatus); return; }
  if (!Check(Session->HasLanSession(),TEXT("LAN host advertises a same-network session as a listen server"))) return;
  int32 Bots=0; for (ACrosshairCharacter* Character:Characters()) Bots+=Character->IsBot() ? 1 : 0;
  if (!Check(Match->bInLobby && Mode->IsInLobby() && !Pawn && Bots==0 && Match->MatchEndsAt<=0,TEXT("A hosted LAN match waits in the lobby: no soldiers, bots or clock"))) return;
  const TArray<int32> Rows=PC->GetVisibleMenuRows();
  if (!Check(PC->IsLobbyHost() && Rows.Contains(PC->LobbyStartRow) && Rows.Contains(PC->LobbyTeamRow) && Me && Me->bLobbyHost,TEXT("The host's lobby offers Start match and team choice"))) return;
  {
   // Random map: the host rolled a real match map, travelled there, and the lobby names it.
   const ECrosshairMatchMap Rolled=Session->LastMatchMap;
   UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO random LAN map rolled %s; loaded %s"),*UCrosshairBotMatch::MapName(Rolled),*MapName);
   if (!Check(Rolled!=ECrosshairMatchMap::Random && UCrosshairBotMatch::MapPackage(Rolled).ToString().EndsWith(MapName.RightChop(MapName.Find(TEXT("L_")))) && Match->MapName==UCrosshairBotMatch::MapName(Rolled),TEXT("A Random LAN map hosts one of the match maps and the lobby shows which"))) return;
  }
  const uint8 Before=Me->Team;
  PC->AdjustMenuRow(PC->LobbyTeamRow,1);
  if (!Check(Before==CrosshairMatchRules::Alpha && Me->Team==CrosshairMatchRules::Bravo,TEXT("The lobby team row switches the player from Alpha to Bravo"))) return;
  Next(70); return;
 }
 case 70:
  if (Elapsed<1) return;
  Capture(TEXT("MenuLobby.png"));
  if (Elapsed<3) return;
  PC->ActivateMenuRow(PC->LobbyStartRow);
  Next(71); return;
 case 71:
 {
  if (!Match || Match->bInLobby || !Pawn || PC->bMenuOpen) { if (Elapsed>30) Check(false,TEXT("Start match leaves the lobby and spawns the host")); return; }
  int32 Bots=0; for (ACrosshairCharacter* Character:Characters()) Bots+=Character->IsBot() ? 1 : 0;
  const ACrosshairSpawnPoint* Start=Mode->GetLastSpawn(PC);
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO lobby start: bots=%d team=%d start=%s"),Bots,Me ? Me->Team : 0,Start ? *Start->Area : TEXT("-"));
  if (!Check(Bots==3 && Me && Me->Team==CrosshairMatchRules::Bravo && Start && Start->InitialTeam==ECrosshairSpawnTeam::Bravo && Match->GetRemainingSeconds()>0,TEXT("Starting from the lobby fills 2v2 with bots and spawns the host on the chosen team"))) return;
  Capture(TEXT("MatchLobbyStarted.png"));
  Session->FindLanMatches();
  Next(17); return;
 }
 case 17:
  if (Session->bSearching && Elapsed<15) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_INFO LAN search: %s"),*Session->LanStatus);
  if (!Check(!Session->bSearching,TEXT("LAN search completes"))) return;
  Session->LeaveMatch(); Next(18); return;
 case 18:
  if (Match || !Pawn || !MapName.Contains(TEXT("L_Practice"))) { if (Elapsed>90) Check(false,TEXT("Leaving the LAN match returns to practice")); return; }
  if (!Check(!Session->HasLanSession(),TEXT("Leaving ends the LAN session"))) return;
  UE_LOG(LogTemp,Display,TEXT("CROSSHAIR_MATCH_OK")); bDone=true; FPlatformMisc::RequestExitWithStatus(false,0); return;
 default: return;
 }
}
