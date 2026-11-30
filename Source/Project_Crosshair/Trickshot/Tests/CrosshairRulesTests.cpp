#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "../CrosshairData.h"
#include "../CrosshairMapLibrary.h"
#include "../CrosshairPractice.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairStickTest, "Crosshair.Input.DeadZoneAndFrameRate", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairStickTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Center is stable"), CrosshairRules::FilterStick(FVector2D(.02,.02), .12f, 1.5f).IsNearlyZero());
	TestTrue(TEXT("Full stick reaches full output"), CrosshairRules::FilterStick(FVector2D(1,0), .12f, 1.5f).Equals(FVector2D(1,0)));
	TestTrue(TEXT("Diagonal stays within unit circle"), CrosshairRules::FilterStick(FVector2D(1,1), .12f, 1.5f).Size() <= 1.0001);
	TestTrue(TEXT("Negative direction preserved"), CrosshairRules::FilterStick(FVector2D(-1,0), .12f, 1.5f).X < 0);
	const FCrosshairSettings Settings;
	for (int32 FPS : {30, 60, 120})
	{
		FVector2D Turn = FVector2D::ZeroVector;
		for (int32 i=0; i<FPS; ++i) Turn += CrosshairRules::StickDelta(FVector2D(1,0), Settings, 0, 1.f/FPS);
		TestTrue(FString::Printf(TEXT("One second yaw at %d FPS"), FPS), FMath::IsNearlyEqual(Turn.X, double(Settings.StickYawSpeed), .001));
	}
	TestTrue(TEXT("ADS scales rotation"), FMath::IsNearlyEqual(CrosshairRules::StickDelta(FVector2D(1,0), Settings, 1, 1).X, double(Settings.StickYawSpeed * Settings.AimSensitivity), .001));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairCalibrationTest, "Crosshair.Input.HardwareDirectionCalibration", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairCalibrationTest::RunTest(const FString& Parameters)
{
	FCrosshairSettings Settings;
	const FVector2D Standard = CrosshairRules::StickDelta(FVector2D(.7,.8),Settings,0,.016f);
	for (int32 X : {-1,1}) for (int32 Y : {-1,1})
	{
		Settings.ControllerAxisDirection = FVector2D(X,Y);
		const FVector2D Input(.7*X,.8*Y);
		TestTrue(TEXT("Device directions normalize independently"), CrosshairRules::StickDelta(Input,Settings,0,.016f).Equals(Standard,.001));
		Settings.bInvertControllerVertical = true;
		const FVector2D Inverted = CrosshairRules::StickDelta(Input,Settings,0,.016f);
		TestTrue(TEXT("User vertical inversion still applies after device normalization"), FMath::IsNearlyEqual(Inverted.X,Standard.X,.001) && FMath::IsNearlyEqual(Inverted.Y,-Standard.Y,.001));
		TestTrue(TEXT("Mouse ignores hardware calibration"), CrosshairRules::MouseDelta(FVector2D(10,10),Settings,0).Equals(FVector2D(1.2,1.2),.001));
		Settings.bInvertControllerVertical = false;
	}
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairFireTest, "Crosshair.Weapon.FireGates", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairFireTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Empty weapon cannot fire"), CrosshairRules::CanFire(0, false, 10, 0));
	TestFalse(TEXT("Reload blocks shots"), CrosshairRules::CanFire(5, true, 10, 0));
	TestFalse(TEXT("Equip/shot delay blocks early shots"), CrosshairRules::CanFire(5, false, 1, 2));
	TestTrue(TEXT("Exact deadline permits shot"), CrosshairRules::CanFire(5, false, 2, 2));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairSurfaceTest, "Crosshair.Target.SupportedSurface", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairSurfaceTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Floor accepted"), UCrosshairPlacementComponent::IsSupportedSurface(FVector::UpVector));
	TestFalse(TEXT("Wall rejected"), UCrosshairPlacementComponent::IsSupportedSurface(FVector::ForwardVector));
	TestFalse(TEXT("Ceiling rejected"), UCrosshairPlacementComponent::IsSupportedSurface(-FVector::UpVector));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairMouseTest, "Crosshair.Input.MouseDisplacement", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairMouseTest::RunTest(const FString& Parameters)
{
    FCrosshairSettings Settings;
    const FVector2D Raw(100, 50);
    const FVector2D Hip = CrosshairRules::MouseDelta(Raw, Settings, 0);
    TestTrue(TEXT("Raw displacement uses only game sensitivity"), Hip.Equals(FVector2D(12,6), .001));
    TestTrue(TEXT("Positive mouse Y looks up"), Hip.Y > 0);
    TestTrue(TEXT("ADS scales both axes"), CrosshairRules::MouseDelta(Raw, Settings, 1).Equals(Hip * Settings.AimSensitivity, .001));
    Settings.MouseSensitivity *= 2;
    TestTrue(TEXT("Sensitivity doubles displacement"), CrosshairRules::MouseDelta(Raw, Settings, 0).Equals(Hip * 2, .001));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairDamageTest, "Crosshair.Target.DamageThresholds", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairDamageTest::RunTest(const FString& Parameters)
{
    float Health = 100;
    for (int32 i=0; i<4; ++i) Health = CrosshairRules::RemainingHealth(Health,20);
    TestTrue(TEXT("Four body hits survive"), Health > 0);
    TestEqual(TEXT("Five body hits defeat"), CrosshairRules::RemainingHealth(Health,20), 0.f);
    Health = CrosshairRules::RemainingHealth(CrosshairRules::RemainingHealth(100,100.f/3),100.f/3);
    TestTrue(TEXT("Two head hits survive"), Health > 0);
    TestEqual(TEXT("Three head hits defeat despite rounding"), CrosshairRules::RemainingHealth(Health,100.f/3), 0.f);
    Health = CrosshairRules::RemainingHealth(CrosshairRules::RemainingHealth(100,100.f/3),100.f/3);
    TestTrue(TEXT("Two heads plus one body survive"), CrosshairRules::RemainingHealth(Health,20) > 0);
    TestEqual(TEXT("Two heads plus two bodies defeat"), CrosshairRules::RemainingHealth(CrosshairRules::RemainingHealth(Health,20),20),0.f);
    TestEqual(TEXT("Sniper single hit defeats"),CrosshairRules::RemainingHealth(100,100),0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairInversionTest, "Crosshair.Input.IndependentControllerInversion", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairInversionTest::RunTest(const FString& Parameters)
{
	FCrosshairSettings Settings;
	TestFalse(TEXT("Horizontal inversion defaults off"), Settings.bInvertControllerHorizontal);
	TestFalse(TEXT("Vertical inversion defaults off"), Settings.bInvertControllerVertical);
	const FVector2D Raw(.6,.8);
	const FVector2D Normal = CrosshairRules::StickDelta(Raw, Settings, 0, 1);
	for (int32 Flags=0; Flags<4; ++Flags)
	{
		Settings.bInvertControllerHorizontal = (Flags & 1) != 0;
		Settings.bInvertControllerVertical = (Flags & 2) != 0;
		const FVector2D Turn = CrosshairRules::StickDelta(Raw, Settings, 0, 1);
		TestTrue(TEXT("Each controller axis inverts independently"), Turn.Equals(FVector2D((Flags & 1) ? -Normal.X : Normal.X, (Flags & 2) ? -Normal.Y : Normal.Y), .001));
		TestTrue(TEXT("ADS preserves inversion and scales rate"), CrosshairRules::StickDelta(Raw, Settings, 1, 1).Equals(Turn * Settings.AimSensitivity, .001));
		TestTrue(TEXT("Mouse does not inherit controller inversion"), CrosshairRules::MouseDelta(Raw, Settings, 0).Equals(Raw * Settings.MouseSensitivity, .001));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairObjTest, "Crosshair.Map.OBJValidation", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairObjTest::RunTest(const FString& Parameters)
{
 FCrosshairMapMesh Mesh; FString Error;
 TestTrue(TEXT("Scaled negative-index quad imports"),UCrosshairMapLibrary::ParseObj(TEXT("v 0 0 0\nv 10 0 0\nv 10 10 0\nv 0 10 0\nf -4 -3 -2 -1\n"),2,Mesh,Error));
 TestEqual(TEXT("Quad becomes two triangles"),Mesh.Triangles.Num(),6);
 TestTrue(TEXT("Centimeter scale applied"),Mesh.Vertices.Contains(FVector(20,20,0)));
 TestTrue(TEXT("Upward shading normal retained"),Mesh.Normals[0].Z>.99);
 TestTrue(TEXT("Collision winding converted for upward floor"),FVector::CrossProduct(Mesh.Vertices[2]-Mesh.Vertices[0],Mesh.Vertices[1]-Mesh.Vertices[0]).Z>0);
 TestFalse(TEXT("Missing vertex rejected"),UCrosshairMapLibrary::ParseObj(TEXT("v 0 0 0\nf 1 2 3\n"),1,Mesh,Error));
 TestTrue(TEXT("Failed parsing leaves no partial geometry"),Mesh.Vertices.IsEmpty());
 TestFalse(TEXT("Nonfinite position rejected"),UCrosshairMapLibrary::ParseObj(TEXT("v nan 0 0\n"),1,Mesh,Error));
 TestFalse(TEXT("Zero scale rejected"),UCrosshairMapLibrary::ParseObj(TEXT("v 0 0 0\n"),0,Mesh,Error));
 TestFalse(TEXT("Empty geometry rejected"),UCrosshairMapLibrary::ParseObj(TEXT("# no faces\n"),1,Mesh,Error));
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairBotTuningTest, "Crosshair.Bots.DifficultyPresets", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairBotTuningTest::RunTest(const FString& Parameters)
{
 auto Previous=UCrosshairBotMatch::TuningFor(ECrosshairBotDifficulty::Easy);
 for (auto Difficulty:{ECrosshairBotDifficulty::Regular,ECrosshairBotDifficulty::Hardened,ECrosshairBotDifficulty::Veteran})
 {
  const auto Next=UCrosshairBotMatch::TuningFor(Difficulty);
  TestTrue(TEXT("Difficulty lowers reaction, aim error and decision latency"),Next.ReactionSeconds<Previous.ReactionSeconds && Next.AimErrorDegrees<Previous.AimErrorDegrees && Next.DecisionSeconds<Previous.DecisionSeconds);
  TestTrue(TEXT("Difficulty increases tracking and movement"),Next.TrackingDegreesPerSecond>Previous.TrackingDegreesPerSecond && Next.MovementSpeed>Previous.MovementSpeed);
  TestTrue(TEXT("Veteran still has reaction latency and aim error"),Next.ReactionSeconds>0 && Next.AimErrorDegrees>0); Previous=Next;
 }
 FCrosshairBotMatchOptions Invalid; Invalid.Difficulty=ECrosshairBotDifficulty(255);Invalid.BotCount=1000;Invalid.ScoreLimit=-5;Invalid.TimeLimitMinutes=0; UCrosshairBotMatch::Validate(Invalid);
 TestTrue(TEXT("Corrupt/unsupported saved options are bounded"),Invalid.Difficulty==ECrosshairBotDifficulty::Regular && Invalid.BotCount==11 && Invalid.ScoreLimit==5 && Invalid.TimeLimitMinutes==1);
 return true;
}

#include "../CrosshairMatch.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairMatchRulesTest, "Crosshair.Match.Rules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairMatchRulesTest::RunTest(const FString& Parameters)
{
 using namespace CrosshairMatchRules;
 // Spawn safety: distance from enemies, enemy sight lines, teammates and repeat use.
 FSpawnContext Safe; Safe.NearestEnemy=3500.f;
 FSpawnContext Near=Safe; Near.NearestEnemy=600.f;
 FSpawnContext Seen=Safe; Seen.VisibleEnemies=1;
 FSpawnContext Reused=Safe; Reused.SecondsSinceUsed=1.f;
 TestTrue(TEXT("Spawns far from enemies beat spawns beside them"),ScoreSpawn(Safe)>ScoreSpawn(Near)+150.f);
 TestTrue(TEXT("Spawns in enemy sight lines are heavily penalised"),ScoreSpawn(Safe)>ScoreSpawn(Seen)+200.f);
 TestTrue(TEXT("A just-used spawn is avoided"),ScoreSpawn(Safe)>ScoreSpawn(Reused));
 FSpawnContext Team=Safe; Team.bTeamMode=true; Team.NearestFriend=800.f;
 FSpawnContext Alone=Team; Alone.NearestFriend=6000.f;
 TestTrue(TEXT("TDM prefers spawning near teammates"),ScoreSpawn(Team)>ScoreSpawn(Alone));
 FSpawnContext Ffa=Team; Ffa.bTeamMode=false;
 TestEqual(TEXT("FFA ignores teammates"),ScoreSpawn(Ffa),ScoreSpawn(Alone));
 // Damage permissions.
 TestFalse(TEXT("TDM friendly fire is off"),CanDamage(true,Alpha,Alpha,false));
 TestTrue(TEXT("TDM enemies can be damaged"),CanDamage(true,Alpha,Bravo,false));
 TestTrue(TEXT("FFA allows damaging anyone"),CanDamage(false,NoTeam,NoTeam,false));
 TestTrue(TEXT("Self-damage is always allowed"),CanDamage(true,Alpha,Alpha,true));
 // Score limit and regeneration.
 TestTrue(TEXT("Limit reached at the limit"),ReachedLimit(30,30));
 TestFalse(TEXT("Below the limit continues"),ReachedLimit(29,30));
 TestFalse(TEXT("A zero limit never ends the match"),ReachedLimit(99,0));
 TestEqual(TEXT("No regeneration during the delay"),RegenerateHealth(40.f,100.f,3.9f,.5f),40.f);
 TestEqual(TEXT("Regeneration after the delay"),RegenerateHealth(40.f,100.f,4.1f,.5f),60.f);
 TestEqual(TEXT("Regeneration caps at max health"),RegenerateHealth(95.f,100.f,10.f,1.f),100.f);
 // Team fill: 6v6 with the player on Alpha.
 TestEqual(TEXT("Player's team gets five bots"),BotsForTeam(6,1),5);
 TestEqual(TEXT("Opposing team gets six bots"),BotsForTeam(6,0),6);
 TestEqual(TEXT("Never negative bots"),BotsForTeam(1,3),0);
 // Saved option bounds and COD defaults.
 FCrosshairBotMatchOptions Defaults;
 TestTrue(TEXT("COD defaults: 8-player FFA to 30, 6v6 TDM to 75, 10 minutes, Nuketown"),Defaults.BotCount==7 && Defaults.ScoreLimit==30 && Defaults.TeamSize==6 && Defaults.TeamScoreLimit==75 && Defaults.TimeLimitMinutes==10 && Defaults.Map==ECrosshairMatchMap::Nuketown);
 FCrosshairBotMatchOptions Invalid; Invalid.Mode=ECrosshairMatchMode(9); Invalid.Map=ECrosshairMatchMap(9); Invalid.TeamSize=40; Invalid.TeamScoreLimit=1;
 UCrosshairBotMatch::Validate(Invalid);
 TestTrue(TEXT("Corrupt mode/map/team options are bounded"),Invalid.Mode==ECrosshairMatchMode::FreeForAll && Invalid.Map==ECrosshairMatchMap::Nuketown && Invalid.TeamSize==6 && Invalid.TeamScoreLimit==10);
 TestTrue(TEXT("Matches run only on Nuketown, Grid and Space Station"),ACrosshairMatchGameMode::IsMatchMap(TEXT("L_Nuketown")) && ACrosshairMatchGameMode::IsMatchMap(TEXT("L_SpaceStation")) && ACrosshairMatchGameMode::IsMatchMap(TEXT("UEDPIE_0_L_Grid")) && !ACrosshairMatchGameMode::IsMatchMap(TEXT("L_Practice")) && !ACrosshairMatchGameMode::IsMatchMap(TEXT("L_UserMap")));
 TestEqual(TEXT("Match maps travel to the COD map packages"),UCrosshairBotMatch::MapPackage(ECrosshairMatchMap::Grid),FName(TEXT("/Game/Crosshair/Maps/L_Grid")));
 return true;
}
#include "../CrosshairMatchSession.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairKillConfirmedTest, "Crosshair.Match.KillConfirmedAndLobby", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairKillConfirmedTest::RunTest(const FString& Parameters)
{
 using namespace CrosshairMatchRules;
 // Mode set: Kill Confirmed is a third, team-based mode with the COD 65 score limit.
 TestTrue(TEXT("TDM and Kill Confirmed are team modes; FFA is not"),UCrosshairBotMatch::IsTeamMode(ECrosshairMatchMode::TeamDeathmatch) && UCrosshairBotMatch::IsTeamMode(ECrosshairMatchMode::KillConfirmed) && !UCrosshairBotMatch::IsTeamMode(ECrosshairMatchMode::FreeForAll));
 TestTrue(TEXT("Mode cycles forward FFA > TDM > KC > FFA"),UCrosshairBotMatch::NextMode(ECrosshairMatchMode::TeamDeathmatch,1)==ECrosshairMatchMode::KillConfirmed && UCrosshairBotMatch::NextMode(ECrosshairMatchMode::KillConfirmed,1)==ECrosshairMatchMode::FreeForAll);
 TestTrue(TEXT("Mode cycles backward FFA > KC"),UCrosshairBotMatch::NextMode(ECrosshairMatchMode::FreeForAll,-1)==ECrosshairMatchMode::KillConfirmed);
 TestEqual(TEXT("Kill Confirmed is named for menus and LAN listings"),UCrosshairBotMatch::ModeName(ECrosshairMatchMode::KillConfirmed),FString(TEXT("Kill Confirmed")));
 FCrosshairBotMatchOptions Options; Options.Mode=ECrosshairMatchMode::KillConfirmed;
 TestEqual(TEXT("COD default: Kill Confirmed to 65"),UCrosshairBotMatch::ScoreLimitFor(Options),65);
 UCrosshairBotMatch::ScoreLimitFor(Options)=500; UCrosshairBotMatch::Validate(Options);
 TestTrue(TEXT("Kill Confirmed limit is bounded and separate from TDM"),Options.ConfirmScoreLimit==200 && Options.TeamScoreLimit==75 && Options.Mode==ECrosshairMatchMode::KillConfirmed);
 TestTrue(TEXT("Kill Confirmed travels with its own mode option"),UCrosshairMatchSession::TravelOptions(Options,true).Contains(TEXT("CrosshairMode=KC?listen?CrosshairLan")));
 TestEqual(TEXT("Score goal text names confirmed kills"),UCrosshairBotMatch::ScoreGoal(ECrosshairMatchMode::KillConfirmed,65),FString(TEXT("First team to 65 confirmed kills")));
 // Tags: enemy kills drop one; collecting it confirms for the enemy, recovering it denies for the victim's team.
 TestTrue(TEXT("An enemy kill drops a tag in Kill Confirmed"),DropsTag(true,Alpha,Bravo));
 TestFalse(TEXT("No tags outside Kill Confirmed"),DropsTag(false,Alpha,Bravo));
 TestFalse(TEXT("Suicides and environmental deaths drop no tag"),DropsTag(true,NoTeam,Bravo) || DropsTag(true,Bravo,Bravo));
 TestTrue(TEXT("Collecting an enemy's tag confirms the kill"),ConfirmsTag(Alpha,Bravo));
 TestFalse(TEXT("Collecting a teammate's tag denies it"),ConfirmsTag(Bravo,Bravo));
 // Lobby team capacity: half the human slots each, rounded up.
 TestEqual(TEXT("Eight players: four per team"),TeamCapacity(8),4);
 TestEqual(TEXT("Odd counts round up"),TeamCapacity(5),3);
 TestTrue(TEXT("A team with room accepts a player"),CanJoinTeam(3,8));
 TestFalse(TEXT("A full team refuses a player"),CanJoinTeam(4,8));
 return true;
}
#include "../CrosshairTrickshot.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairTrickshotLabelTest, "Crosshair.Match.KillLabels", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairTrickshotLabelTest::RunTest(const FString& Parameters)
{
 using namespace CrosshairTrickshotRules;
 FKillContext Plain; Plain.Weapon=TEXT("Assault Rifle"); Plain.bAiming=true; Plain.DistanceMeters=12.f;
 TestEqual(TEXT("Aimed close kill is a plain kill"),Describe(Plain),FString(TEXT("Kill - Assault Rifle, 12 m")));
 TestFalse(TEXT("Plain kill gets no trickshot banner"),IsTrickshot(Plain));
 FKillContext Blind=Plain; Blind.bAiming=false;
 TestTrue(TEXT("Unaimed rifle kill is labelled hip-fire"),Describe(Blind).StartsWith(TEXT("Hip-fire")));
 TestFalse(TEXT("Hip-fire alone is not a banner trickshot"),IsTrickshot(Blind));
 FKillContext Classic; Classic.Weapon=TEXT("Sniper"); Classic.bScopedWeapon=true; Classic.bAirborne=true; Classic.SpinDegrees=400.f; Classic.bHeadshot=true; Classic.DistanceMeters=45.f;
 TestEqual(TEXT("Classic trickshot label"),Describe(Classic),FString(TEXT("Mid-air 360 No-scope Headshot Long shot - Sniper, 45 m")));
 TestTrue(TEXT("Classic trickshot gets the banner"),IsTrickshot(Classic));
 FKillContext Spin=Classic; Spin.SpinDegrees=760.f;
 TestTrue(TEXT("Two full spins label as 720"),Describe(Spin).Contains(TEXT("720")) && !Describe(Spin).Contains(TEXT("360")));
 FKillContext Bang=Plain; Bang.bWallbang=true;
 TestTrue(TEXT("Wallbang with any gun is a trickshot"),IsTrickshot(Bang) && Describe(Bang).StartsWith(TEXT("Wallbang")));
 FKillContext Axe; Axe.Weapon=TEXT("Tomahawk"); Axe.bLethal=true; Axe.DistanceMeters=16.f;
 TestTrue(TEXT("Lethals never count as no-scope/hip-fire; 15 m+ tomahawk is a long shot"),Describe(Axe)==TEXT("Long shot - Tomahawk, 16 m") && IsTrickshot(Axe));
 TestFalse(TEXT("Labels never contain the menu separator"),Describe(Classic).Contains(TEXT(": ")));
 return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS
#include "../CrosshairLocomotion.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairLocomotionWeightsTest, "Crosshair.Animation.LocomotionWeights", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairLocomotionWeightsTest::RunTest(const FString& Parameters)
{
 using namespace CrosshairLocomotion;
 auto Sum=[](const FWeights& W){ float Total=W.Idle; for (int32 i=0;i<Directions;++i) Total+=W.Walk[i]+W.Jog[i]; return Total; };
 const FWeights Still=Compute(0.f,0.f);
 TestEqual(TEXT("Standing still is pure idle"),Still.Idle,1.f);
 const FWeights SlowForward=Compute(WalkSpeed*.5f,0.f);
 TestTrue(TEXT("Half walk speed blends idle and forward walk"),FMath::IsNearlyEqual(SlowForward.Idle,.5f) && FMath::IsNearlyEqual(SlowForward.Walk[0],.5f));
 const FWeights RunRight=Compute(JogSpeed,90.f);
 TestTrue(TEXT("Jog speed to the right is the right jog cycle"),FMath::IsNearlyEqual(RunRight.Jog[2],1.f) && RunRight.Idle<=0.f);
 const FWeights Diagonal=Compute(JogSpeed,22.5f);
 TestTrue(TEXT("Between forward and forward-right blends both evenly"),FMath::IsNearlyEqual(Diagonal.Jog[0],.5f) && FMath::IsNearlyEqual(Diagonal.Jog[1],.5f));
 const FWeights Back=Compute(JogSpeed,-180.f);
 TestTrue(TEXT("Moving backwards uses the backward cycle"),FMath::IsNearlyEqual(Back.Jog[4],1.f));
 const FWeights BackLeft=Compute((WalkSpeed+JogSpeed)*.5f,-135.f);
 TestTrue(TEXT("Backward-left between walk and jog"),FMath::IsNearlyEqual(BackLeft.Walk[5],.5f) && FMath::IsNearlyEqual(BackLeft.Jog[5],.5f));
 for (const FWeights& W:{Still,SlowForward,RunRight,Diagonal,Back,BackLeft}) TestTrue(TEXT("Weights always sum to one"),FMath::IsNearlyEqual(Sum(W),1.f,1e-4f));
 TestTrue(TEXT("Sprint speeds up the jog cycle (no foot sliding)"),PlayRate(680.f)>1.4f && PlayRate(JogSpeed)==1.f);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairRandomMapTest, "Crosshair.Match.RandomMap", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairRandomMapTest::RunTest(const FString& Parameters)
{
 TestTrue(TEXT("Map row cycles Nuketown > Grid > Space Station > Random > Nuketown"),UCrosshairBotMatch::NextMap(ECrosshairMatchMap::SpaceStation,1)==ECrosshairMatchMap::Random && UCrosshairBotMatch::NextMap(ECrosshairMatchMap::Random,1)==ECrosshairMatchMap::Nuketown);
 TestTrue(TEXT("Map row cycles backward Nuketown > Random"),UCrosshairBotMatch::NextMap(ECrosshairMatchMap::Nuketown,-1)==ECrosshairMatchMap::Random);
 TestEqual(TEXT("Random is named in menus"),UCrosshairBotMatch::MapName(ECrosshairMatchMap::Random),FString(TEXT("Random")));
 FCrosshairBotMatchOptions Options; Options.Map=ECrosshairMatchMap::Random; UCrosshairBotMatch::Validate(Options);
 TestTrue(TEXT("Random is a saved, valid choice"),Options.Map==ECrosshairMatchMap::Random);
 TestTrue(TEXT("Random resolves to each match map"),UCrosshairBotMatch::ResolveMap(ECrosshairMatchMap::Random,0.f)==ECrosshairMatchMap::Nuketown && UCrosshairBotMatch::ResolveMap(ECrosshairMatchMap::Random,.5f)==ECrosshairMatchMap::Grid && UCrosshairBotMatch::ResolveMap(ECrosshairMatchMap::Random,.999f)==ECrosshairMatchMap::SpaceStation);
 TestTrue(TEXT("A chosen map is never changed"),UCrosshairBotMatch::ResolveMap(ECrosshairMatchMap::Grid,.999f)==ECrosshairMatchMap::Grid);
 TSet<ECrosshairMatchMap> Seen;
 for (int32 i=0;i<200;++i) { const ECrosshairMatchMap Map=UCrosshairBotMatch::ResolveMap(ECrosshairMatchMap::Random); Seen.Add(Map); TestTrue(TEXT("Random never stays Random"),Map!=ECrosshairMatchMap::Random); }
 TestEqual(TEXT("Random rolls reach all three maps"),Seen.Num(),3);
 TestEqual(TEXT("Every resolved map has a package"),UCrosshairBotMatch::MapPackage(UCrosshairBotMatch::ResolveMap(ECrosshairMatchMap::Random,.7f)),FName(TEXT("/Game/Crosshair/Maps/L_SpaceStation")));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairMatchDamageTest, "Crosshair.Weapon.MatchDamage", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairMatchDamageTest::RunTest(const FString& Parameters)
{
 using namespace CrosshairRules;
 // Hit zones from the mannequin skeleton.
 TestTrue(TEXT("Head bone is a headshot"),ZoneForBone(TEXT("head"))==EHitZone::Head);
 TestTrue(TEXT("Arm and leg bones are limbs"),ZoneForBone(TEXT("lowerarm_l"))==EHitZone::Limb && ZoneForBone(TEXT("thigh_r"))==EHitZone::Limb && ZoneForBone(TEXT("calf_l"))==EHitZone::Limb && ZoneForBone(TEXT("hand_r"))==EHitZone::Limb);
 TestTrue(TEXT("Torso and neck bones are body hits"),ZoneForBone(TEXT("spine_03"))==EHitZone::Body && ZoneForBone(TEXT("pelvis"))==EHitZone::Body && ZoneForBone(TEXT("neck_01"))==EHitZone::Body);
 // The real weapon assets, as tuned by Scripts/tune_match_damage.py.
 const auto* Sniper=LoadObject<UCrosshairWeaponDefinition>(nullptr,TEXT("/Game/Crosshair/Weapons/DA_Sniper.DA_Sniper"));
 const auto* AR=LoadObject<UCrosshairWeaponDefinition>(nullptr,TEXT("/Game/Crosshair/Weapons/DA_AR.DA_AR"));
 const auto* SMG=LoadObject<UCrosshairWeaponDefinition>(nullptr,TEXT("/Game/Crosshair/Weapons/DA_SMG.DA_SMG"));
 if (!TestTrue(TEXT("Weapon definitions load"),Sniper && AR && SMG)) return false;
 auto ShotsToKill=[](float Damage){ return FMath::CeilToInt(100.f/FMath::Max(Damage,.01f)); };
 // Sniper: one shot to the head or torso at any range; two to an arm or leg.
 TestEqual(TEXT("Sniper torso is a one-shot kill up close"),ShotsToKill(MatchDamage(*Sniper,500.f,EHitZone::Body)),1);
 TestEqual(TEXT("Sniper torso is a one-shot kill across the map"),ShotsToKill(MatchDamage(*Sniper,8000.f,EHitZone::Body)),1);
 TestEqual(TEXT("Sniper limb hit is not a one-shot kill"),ShotsToKill(MatchDamage(*Sniper,2000.f,EHitZone::Limb)),2);
 // AR: 3 shots close, 4 at range, 2 headshots close.
 TestEqual(TEXT("AR close: 40 damage, 3 shots"),MatchDamage(*AR,1000.f,EHitZone::Body),40.f);
 TestEqual(TEXT("AR far: 30 damage, 4 shots"),ShotsToKill(MatchDamage(*AR,6000.f,EHitZone::Body)),4);
 TestEqual(TEXT("AR falloff is halfway at 37.5 m"),MatchDamage(*AR,3750.f,EHitZone::Body),35.f);
 TestEqual(TEXT("AR headshots: 2 to kill"),ShotsToKill(MatchDamage(*AR,1000.f,EHitZone::Head)),2);
 // SMG: never a one-shot kill; 3 shots close, 5 at range, AR wins past 10 m.
 for (const float Distance:{100.f,500.f,1000.f,2500.f,6000.f})
  for (const EHitZone Zone:{EHitZone::Body,EHitZone::Head,EHitZone::Limb})
   TestTrue(FString::Printf(TEXT("SMG never one-shots (%.0f m)"),Distance/100.f),MatchDamage(*SMG,Distance,Zone)<100.f);
 TestEqual(TEXT("SMG close: 3 shots"),ShotsToKill(MatchDamage(*SMG,500.f,EHitZone::Body)),3);
 TestEqual(TEXT("SMG at 25 m+: 5 shots"),ShotsToKill(MatchDamage(*SMG,3000.f,EHitZone::Body)),5);
 TestTrue(TEXT("At 20 m the AR out-damages the SMG"),MatchDamage(*AR,2000.f,EHitZone::Body)>MatchDamage(*SMG,2000.f,EHitZone::Body));
 TestTrue(TEXT("Up close the SMG kills faster (higher fire rate, same shots)"),ShotsToKill(MatchDamage(*SMG,500.f,EHitZone::Body))*SMG->ShotInterval<ShotsToKill(MatchDamage(*AR,500.f,EHitZone::Body))*AR->ShotInterval);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairStanceRulesTest, "Crosshair.Movement.StanceRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairStanceRulesTest::RunTest(const FString&)
{
 using namespace CrosshairStanceRules;
 TestTrue(TEXT("Lower stances use smaller capsules: crouch > slide > dive > prone"),CrouchHalfHeight>SlideHalfHeight && SlideHalfHeight>DiveHalfHeight && DiveHalfHeight>ProneHalfHeight);
 TestTrue(TEXT("The prone capsule keeps the soldier's 34 cm radius valid"),ProneHalfHeight>=34.f);
 TestTrue(TEXT("Normal leaves eye height to standing or crouching"),EyeOffset(ECrosshairStance::Normal)<0.f);
 TestTrue(TEXT("Eyes sit lowest when prone"),EyeOffset(ECrosshairStance::Prone)<EyeOffset(ECrosshairStance::Dive) && EyeOffset(ECrosshairStance::Dive)<EyeOffset(ECrosshairStance::Slide));
 TestEqual(TEXT("A slide starts at entry speed"),SlideSpeed(950.f,220.f,0.f),950.f);
 TestEqual(TEXT("A slide ends at crouch speed"),SlideSpeed(950.f,220.f,1.f),220.f);
 TestTrue(TEXT("A slide keeps most of its speed early on"),SlideSpeed(950.f,220.f,.3f)>850.f);
 TestEqual(TEXT("Slide speed clamps past the end"),SlideSpeed(950.f,220.f,3.f),220.f);
 using CrosshairLocomotion::LayFor;
 TestEqual(TEXT("Normal does not lay the body out"),LayFor(ECrosshairStance::Normal).Tilt,0.f);
 TestTrue(TEXT("Prone is face down and nearly flat"),LayFor(ECrosshairStance::Prone).Tilt<-70.f && LayFor(ECrosshairStance::Prone).PelvisZ<25.f);
 TestTrue(TEXT("A slide leans back, feet first"),LayFor(ECrosshairStance::Slide).Tilt>30.f);
 TestTrue(TEXT("A dive goes head first"),LayFor(ECrosshairStance::Dive).Tilt<-60.f);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairClassRulesTest, "Crosshair.Weapon.ClassRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairClassRulesTest::RunTest(const FString&)
{
 using namespace CrosshairLoadoutRules;
 TestTrue(TEXT("Sniper, AR and SMG are primaries"),IsPrimary(Sniper) && IsPrimary(AR) && IsPrimary(SMG));
 TestFalse(TEXT("The pistol is not a primary"),IsPrimary(Pistol));
 TestTrue(TEXT("SMG and pistol are secondaries"),IsSecondary(SMG) && IsSecondary(Pistol));
 TestFalse(TEXT("Sniper and AR are not secondaries"),IsSecondary(Sniper) || IsSecondary(AR));
 int32 P=Sniper,S=AR; Sanitize(P,S);
 TestTrue(TEXT("An old sniper + AR save keeps the sniper and gets a legal secondary"),P==Sniper && S==SMG);
 P=SMG; S=Sniper; Sanitize(P,S);
 TestTrue(TEXT("An SMG primary falls back to the pistol"),P==SMG && S==Pistol);
 P=Pistol; S=Pistol; Sanitize(P,S);
 TestTrue(TEXT("A pistol primary is replaced"),IsPrimary(P) && S==Pistol);
 P=SMG; S=SMG; Sanitize(P,S);
 TestTrue(TEXT("The same gun cannot fill both slots"),S==Pistol);
 P=AR; S=SMG; StepPrimary(P,S,1);
 TestTrue(TEXT("Stepping onto the SMG moves the secondary to the pistol"),P==SMG && S==Pistol);
 StepSecondary(P,S);
 TestEqual(TEXT("An SMG primary leaves only the pistol"),S,Pistol);
 P=Sniper; StepSecondary(P,S);
 TestEqual(TEXT("Otherwise the secondary swaps to the SMG"),S,SMG);
 for (int32 Step=0;Step<9;++Step) { StepPrimary(P,S,Step%2 ? -1 : 1); TestTrue(TEXT("Menu stepping stays legal"),IsPrimary(P) && IsSecondary(S) && P!=S); }
 const auto* Gun=LoadObject<UCrosshairWeaponDefinition>(nullptr,TEXT("/Game/Crosshair/Weapons/DA_Pistol.DA_Pistol"));
 if (TestNotNull(TEXT("Pistol definition exists"),Gun))
 {
  TestFalse(TEXT("The pistol is semi-automatic"),Gun->bAutomatic);
  TestNotNull(TEXT("The pistol has a model"),Gun->PresentationMesh.Get());
  const auto* AssaultRifle=LoadObject<UCrosshairWeaponDefinition>(nullptr,TEXT("/Game/Crosshair/Weapons/DA_AR.DA_AR"));
  TestTrue(TEXT("The pistol hits softer than the AR"),AssaultRifle && Gun->MatchMaxDamage<AssaultRifle->MatchMaxDamage);
 }
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairOnlineCodeTest, "Crosshair.Match.OnlineCode", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairOnlineCodeTest::RunTest(const FString&)
{
 using namespace CrosshairOnlineCode;
 for (int32 i=0;i<200;++i) { const FString Code=Generate(); TestTrue(TEXT("Generated codes are valid"),IsValid(Code)); TestFalse(TEXT("No misreadable characters"),Code.Contains(TEXT("0")) || Code.Contains(TEXT("O")) || Code.Contains(TEXT("1")) || Code.Contains(TEXT("I"))); }
 TestEqual(TEXT("Codes are six characters"),Length,6);
 TestEqual(TEXT("Typing is forgiving"),Normalize(TEXT(" k7-qxm4 ")),FString(TEXT("K7QXM4")));
 TestEqual(TEXT("Input stops at the code length"),Normalize(TEXT("ABCDEFGH")),FString(TEXT("ABCDEF")));
 TestFalse(TEXT("Short codes are rejected"),IsValid(TEXT("ABCDE")));
 TestFalse(TEXT("Empty codes are rejected"),IsValid(FString()));
 // Codes come from the OS random source: 200 draws from 2^30 should not repeat.
 TSet<FString> Seen; for (int32 i=0;i<200;++i) Seen.Add(Generate());
 TestTrue(TEXT("Generated codes do not repeat"),Seen.Num()>=199);
 // The listing never shows the code: it carries a fixed-length hash that the joiner can recompute.
 const FString Key=ListingKey(TEXT("K7QXM4"));
 TestEqual(TEXT("Listing key is a SHA-1 hex digest"),Key.Len(),40);
 TestFalse(TEXT("Listing key does not contain the code"),Key.Contains(TEXT("K7QXM4")));
 TestEqual(TEXT("Host and joiner derive the same listing key"),ListingKey(TEXT("K7QXM4")),Key);
 TestNotEqual(TEXT("Different codes give different listing keys"),ListingKey(TEXT("K7QXM5")),Key);
 TestTrue(TEXT("The right code matches"),Matches(TEXT("K7QXM4"),TEXT("K7QXM4")));
 TestFalse(TEXT("A wrong code does not match"),Matches(TEXT("K7QXM4"),TEXT("K7QXM5")));
 TestFalse(TEXT("A missing code does not match"),Matches(TEXT("K7QXM4"),FString()));
 TestFalse(TEXT("No code is ever expected to be empty"),Matches(FString(),FString()));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairJoinGateTest, "Crosshair.Security.JoinGate", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairJoinGateTest::RunTest(const FString&)
{
 FCrosshairJoinGate Gate;
 Gate.Reset(TEXT("K7QXM4"));
 TestTrue(TEXT("The right code gets in"),Gate.Check(TEXT("EOS:friend"),TEXT("K7QXM4")).IsEmpty());
 TestFalse(TEXT("No code is refused"),Gate.Check(TEXT("EOS:stranger"),FString()).IsEmpty());
 TestFalse(TEXT("A wrong code is refused"),Gate.Check(TEXT("EOS:stranger"),TEXT("AAAAAA")).IsEmpty());
 for (int32 i=0;i<FCrosshairJoinGate::MaxFailures;++i) Gate.Check(TEXT("EOS:guesser"),TEXT("AAAAAA"));
 TestEqual(TEXT("Repeated wrong codes lock the address out, even with the right code"),Gate.Check(TEXT("EOS:guesser"),TEXT("K7QXM4")),FString(TEXT("Too many wrong codes for this match.")));
 TestTrue(TEXT("Other players are unaffected by a lockout"),Gate.Check(TEXT("EOS:friend"),TEXT("K7QXM4")).IsEmpty());
 Gate.Removed.Add(TEXT("EOS:friend"));
 TestEqual(TEXT("A removed player cannot rejoin with the code"),Gate.Check(TEXT("EOS:friend"),TEXT("K7QXM4")),FString(TEXT("The host removed you from this match.")));
 Gate.Reset(TEXT("BBBBBB"));
 TestTrue(TEXT("A new session forgets lockouts and removals"),Gate.Check(TEXT("EOS:guesser"),TEXT("BBBBBB")).IsEmpty() && Gate.Check(TEXT("EOS:friend"),TEXT("BBBBBB")).IsEmpty());
 TestFalse(TEXT("The old code stops working"),Gate.Check(TEXT("EOS:other"),TEXT("K7QXM4")).IsEmpty());
 Gate.Reset();
 TestTrue(TEXT("LAN lobbies need no code"),Gate.Check(TEXT("192.168.1.20"),FString()).IsEmpty());
 Gate.Removed.Add(TEXT("192.168.1.20"));
 TestFalse(TEXT("LAN still keeps removed players out"),Gate.Check(TEXT("192.168.1.20"),FString()).IsEmpty());
 return true;
}
#include "../CrosshairStance.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairMatchLoadoutGateTest, "Crosshair.Security.MatchLoadoutGate", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairMatchLoadoutGateTest::RunTest(const FString&)
{
 using namespace CrosshairLoadoutRules;
 TestTrue(TEXT("A fresh soldier takes its class"),AcceptsMatchLoadout(true,2,false,false,.4f));
 TestFalse(TEXT("A second request in the same life is refused (no ammo or lethal refill)"),AcceptsMatchLoadout(true,2,false,true,.6f));
 TestFalse(TEXT("A request long after spawning is refused"),AcceptsMatchLoadout(true,2,false,false,SpawnLoadoutSeconds+1.f));
 TestFalse(TEXT("A dead soldier cannot restock"),AcceptsMatchLoadout(true,2,true,false,.4f));
 TestFalse(TEXT("Practice has no networked class requests"),AcceptsMatchLoadout(false,2,false,false,.4f));
 TestFalse(TEXT("A soldier without two weapons is skipped"),AcceptsMatchLoadout(true,1,false,false,.4f));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairServerStanceTest, "Crosshair.Security.ServerStanceGate", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairServerStanceTest::RunTest(const FString&)
{
 using namespace CrosshairStanceRules;
 using S=ECrosshairStance;
 // From, To, can act, recently grounded, sprint held, dive cooled down, room to rise
 TestTrue(TEXT("Sprinting on the ground can dive"),ServerAllows(S::Normal,S::Dive,true,true,true,true,true));
 TestFalse(TEXT("No dive in mid-air"),ServerAllows(S::Normal,S::Dive,true,false,true,true,true));
 TestFalse(TEXT("No dive without sprinting"),ServerAllows(S::Normal,S::Dive,true,true,false,true,true));
 TestFalse(TEXT("No dive during the cooldown"),ServerAllows(S::Normal,S::Dive,true,true,true,false,true));
 TestFalse(TEXT("No dive out of a slide or prone"),ServerAllows(S::Slide,S::Dive,true,true,true,true,true) || ServerAllows(S::Prone,S::Dive,true,true,true,true,true));
 TestFalse(TEXT("No dive while dead"),ServerAllows(S::Normal,S::Dive,false,true,true,true,true));
 TestTrue(TEXT("Sprinting on the ground can slide"),ServerAllows(S::Normal,S::Slide,true,true,true,false,true));
 TestFalse(TEXT("No slide from a standstill"),ServerAllows(S::Normal,S::Slide,true,true,false,true,true));
 TestFalse(TEXT("No slide in mid-air"),ServerAllows(S::Normal,S::Slide,true,false,true,true,true));
 TestTrue(TEXT("Lying down on the ground"),ServerAllows(S::Normal,S::Prone,true,true,false,false,true));
 TestFalse(TEXT("No lying down in mid-air"),ServerAllows(S::Normal,S::Prone,true,false,false,false,true));
 TestTrue(TEXT("A dive lands prone"),ServerAllows(S::Dive,S::Prone,true,false,false,false,true));
 TestTrue(TEXT("Getting up with room"),ServerAllows(S::Prone,S::Normal,true,true,false,false,true));
 TestFalse(TEXT("No standing up inside a ceiling"),ServerAllows(S::Prone,S::Normal,true,true,false,false,false));
 TestTrue(TEXT("A slide always ends"),ServerAllows(S::Slide,S::Normal,true,false,false,false,false));
 TestTrue(TEXT("Death resets the stance"),ServerAllows(S::Prone,S::Normal,false,false,false,false,false));
 TestFalse(TEXT("Same stance is ignored"),ServerAllows(S::Prone,S::Prone,true,true,true,true,true));
 TestFalse(TEXT("Out-of-range stance values are refused"),ServerAllows(S::Normal,static_cast<S>(7),true,true,true,true,true));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairAttachmentRulesTest, "Crosshair.Weapon.AttachmentRules", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairAttachmentRulesTest::RunTest(const FString&)
{
 using namespace CrosshairAttachmentRules;
 using ESlot=ECrosshairAttachmentSlot;
 const FKind Sniper{false,true}, Rifle{false,false}, Sidearm{true,false};
 TestEqual(TEXT("Six slots"),SlotCount,6);
 TestEqual(TEXT("Three changes at a time"),MaxChanged,3);
 // Optics: iron sights on a sniper, a full scope on a rifle, never a scope on a pistol.
 TestTrue(TEXT("A sniper can swap its scope for iron sights or a red dot"),IsAllowed(ESlot::Optic,IronSights,Sniper) && IsAllowed(ESlot::Optic,RedDotSight,Sniper));
 TestFalse(TEXT("A sniper already has a full scope"),IsAllowed(ESlot::Optic,FullScope,Sniper));
 TestTrue(TEXT("A rifle can take a full scope"),IsAllowed(ESlot::Optic,FullScope,Rifle));
 TestFalse(TEXT("A rifle already has iron sights"),IsAllowed(ESlot::Optic,IronSights,Rifle));
 TestFalse(TEXT("A pistol takes no full scope, foregrip or stock"),IsAllowed(ESlot::Optic,FullScope,Sidearm) || IsAllowed(ESlot::Underbarrel,1,Sidearm) || IsAllowed(ESlot::Stock,1,Sidearm));
 TestTrue(TEXT("A pistol takes a suppressor and a laser"),IsAllowed(ESlot::Muzzle,1,Sidearm) && IsAllowed(ESlot::Underbarrel,2,Sidearm));
 // The limit: three slots may differ from standard; a fourth cannot be added until one is put back.
 FCrosshairAttachments A;
 TestTrue(TEXT("First change"),Step(A,ESlot::Optic,1,Rifle)==EStepResult::Changed && A.Optic==RedDotSight);
 TestTrue(TEXT("Second change"),Step(A,ESlot::Muzzle,1,Rifle)==EStepResult::Changed && A.Muzzle==1);
 TestTrue(TEXT("Third change"),Step(A,ESlot::Magazine,1,Rifle)==EStepResult::Changed && A.Magazine==1);
 TestEqual(TEXT("Three in use"),CountChanged(A),3);
 TestTrue(TEXT("A fourth slot is refused at the limit"),Step(A,ESlot::Stock,1,Rifle)==EStepResult::AtLimit && A.Stock==0);
 TestTrue(TEXT("A slot already in use can still change"),Step(A,ESlot::Muzzle,1,Rifle)==EStepResult::Changed && A.Muzzle==2);
 TestTrue(TEXT("Stepping past the last option returns to standard"),Step(A,ESlot::Muzzle,1,Rifle)==EStepResult::Changed && A.Muzzle==0);
 TestTrue(TEXT("Freeing a slot lets another change"),Step(A,ESlot::Stock,-1,Rifle)==EStepResult::Changed && A.Stock==2);
 FCrosshairAttachments P;
 TestTrue(TEXT("A pistol has no stock options"),Step(P,ESlot::Stock,1,Sidearm)==EStepResult::NoOptions && P.Stock==0);
 TestTrue(TEXT("Rifle optics cycle standard, red dot, full scope"),Step(P,ESlot::Optic,1,Rifle)==EStepResult::Changed && P.Optic==RedDotSight
  && Step(P,ESlot::Optic,1,Rifle)==EStepResult::Changed && P.Optic==FullScope && Step(P,ESlot::Optic,1,Rifle)==EStepResult::Changed && P.Optic==FactoryOptic);
 // Sanitize: what a joined player sends is made legal on the host.
 FCrosshairAttachments Bad; Bad.Optic=FullScope; Bad.Muzzle=1; Bad.Barrel=1; Bad.Magazine=2; Bad.Underbarrel=1; Bad.Stock=9;
 Sanitize(Bad,Sidearm);
 TestTrue(TEXT("Illegal pistol parts become standard"),Bad.Optic==0 && Bad.Underbarrel==0 && Bad.Stock==0);
 TestEqual(TEXT("At most three changes survive"),CountChanged(Bad),3);
 FCrosshairAttachments Many; Many.Muzzle=1; Many.Barrel=1; Many.Magazine=1; Many.Underbarrel=1; Many.Stock=1;
 Sanitize(Many,Rifle);
 TestTrue(TEXT("The first three changes are kept"),Many.Muzzle==1 && Many.Barrel==1 && Many.Magazine==1 && Many.Underbarrel==0 && Many.Stock==0);
 TestEqual(TEXT("Option names"),OptionName(ESlot::Optic,0,Sniper)+TEXT("/")+OptionName(ESlot::Optic,0,Rifle)+TEXT("/")+OptionName(ESlot::Muzzle,1,Rifle),FString(TEXT("Sniper scope/Iron sights/Suppressor")));
 // Effects on a weapon copy.
 auto* W=NewObject<UCrosshairWeaponDefinition>();
 W->AimStyle=ECrosshairAimStyle::Scope; W->AimFOV=35; W->AimSeconds=.3f; W->MagazineSize=5; W->ReloadSeconds=2; W->IronSightHeight=12.3f; W->AimOffset=FVector(35,0,-15);
 FCrosshairAttachments Iron; Iron.Optic=IronSights; Iron.Magazine=1; Iron.Stock=1;
 Apply(*W,Iron,Sniper);
 TestTrue(TEXT("Iron sights on a sniper: no scope view, wider zoom, faster aim, sight line centred"),W->AimStyle==ECrosshairAimStyle::IronSights && W->AimFOV>=55 && W->AimSeconds<.3f && FMath::IsNearlyEqual(W->AimOffset.Z,-12.3,.001));
 TestEqual(TEXT("Extended mag: 5 -> 8 rounds"),W->MagazineSize,8);
 TestTrue(TEXT("Light stock: faster movement"),W->MoveSpeedMultiplier>1.f);
 auto* R=NewObject<UCrosshairWeaponDefinition>();
 R->AimFOV=65; R->RecoilDegrees=.5f; R->OpticMount=FVector(6,0,10.7f);
 FCrosshairAttachments Scoped; Scoped.Optic=FullScope; Scoped.Underbarrel=1; Scoped.Muzzle=1;
 Apply(*R,Scoped,Rifle);
 TestTrue(TEXT("Full scope on a rifle: scope view and high zoom"),R->AimStyle==ECrosshairAimStyle::Scope && R->AimFOV<=30);
 TestTrue(TEXT("Foregrip and suppressor cut recoil; suppressor marks the weapon"),R->RecoilDegrees<.5f*.7f && R->bSuppressed);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCrosshairWeaponModelsTest, "Crosshair.Weapon.Models", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FCrosshairWeaponModelsTest::RunTest(const FString&)
{
 using namespace CrosshairLoadoutRules;
 // Menu stepping across models: every primary model in turn, never an illegal pair.
 const TArray<int32> Counts={2,2,2,2};
 int32 P=Sniper,PV=0,S=SMG,SV=1;
 TArray<FString> Seen;
 for (int32 i=0;i<6;++i) { StepPrimaryModel(P,PV,S,SV,1,Counts); Seen.Add(FString::Printf(TEXT("%d.%d"),P,PV)); TestTrue(TEXT("Legal pair"),IsPrimary(P) && IsSecondary(S) && P!=S); }
 TestEqual(TEXT("Six primary models in order"),FString::Join(Seen,TEXT(" ")),FString(TEXT("0.1 1.0 1.1 2.0 2.1 0.0")));
 P=Sniper; S=SMG; SV=0; Seen.Reset();
 for (int32 i=0;i<4;++i) { StepSecondaryModel(P,S,SV,1,Counts); Seen.Add(FString::Printf(TEXT("%d.%d"),S,SV)); }
 TestEqual(TEXT("Four secondary models"),FString::Join(Seen,TEXT(" ")),FString(TEXT("2.1 3.0 3.1 2.0")));
 P=SMG; S=Pistol; SV=0; StepSecondaryModel(P,S,SV,1,Counts);
 TestTrue(TEXT("An SMG primary leaves the pistol models"),S==Pistol && SV==1);
 // The real assets: two models per type, each with its own model, name and movement speed.
 const TCHAR* Paths[]={TEXT("DA_Sniper"),TEXT("DA_DSR50"),TEXT("DA_AR"),TEXT("DA_AK47"),TEXT("DA_SMG"),TEXT("DA_UMP45"),TEXT("DA_Pistol"),TEXT("DA_DesertEagle")};
 const TCHAR* Names[]={TEXT("Intervention"),TEXT("DSR-50"),TEXT("M4A1"),TEXT("AK-47"),TEXT("MP5"),TEXT("UMP45"),TEXT("M9"),TEXT("Desert Eagle")};
 const UCrosshairWeaponDefinition* Loaded[8]={};
 for (int32 i=0;i<8;++i)
 {
  Loaded[i]=LoadObject<UCrosshairWeaponDefinition>(nullptr,*FString::Printf(TEXT("/Game/Crosshair/Weapons/%s.%s"),Paths[i],Paths[i]));
  if (!TestNotNull(FString::Printf(TEXT("%s loads"),Paths[i]),Loaded[i])) return false;
  TestEqual(FString::Printf(TEXT("%s name"),Paths[i]),Loaded[i]->DisplayName.ToString(),FString(Names[i]));
  TestEqual(FString::Printf(TEXT("%s type"),Paths[i]),Loaded[i]->Category,i/2);
  TestTrue(FString::Printf(TEXT("%s has a model and four camos"),Paths[i]),Loaded[i]->PresentationMesh!=nullptr && Loaded[i]->Skins.Num()==4);
 }
 for (int32 Type=0;Type<4;++Type)
 {
  const auto* First=Loaded[Type*2]; const auto* Second=Loaded[Type*2+1];
  TestTrue(FString::Printf(TEXT("%s and %s look different"),Names[Type*2],Names[Type*2+1]),First->PresentationMesh!=Second->PresentationMesh);
  TestFalse(FString::Printf(TEXT("%s and %s move at different speeds"),Names[Type*2],Names[Type*2+1]),FMath::IsNearlyEqual(First->MoveSpeedMultiplier,Second->MoveSpeedMultiplier));
 }
 TestTrue(TEXT("Snipers keep their scope as the standard optic"),Loaded[0]->AimStyle==ECrosshairAimStyle::Scope && Loaded[1]->AimStyle==ECrosshairAimStyle::Scope);
 TestTrue(TEXT("The DSR-50 is slower to move with than the Intervention"),Loaded[1]->MoveSpeedMultiplier<Loaded[0]->MoveSpeedMultiplier);
 // Match damage of the second models (100 health).
 auto ShotsToKill=[](float Damage){ return FMath::CeilToInt(100.f/FMath::Max(Damage,.01f)); };
 TestEqual(TEXT("DSR-50: one-shot torso kill"),ShotsToKill(CrosshairRules::MatchDamage(*Loaded[1],6000.f,CrosshairRules::EHitZone::Body)),1);
 TestEqual(TEXT("AK-47: three shots even at range"),ShotsToKill(CrosshairRules::MatchDamage(*Loaded[3],6000.f,CrosshairRules::EHitZone::Body)),3);
 TestEqual(TEXT("Desert Eagle: two shots up close"),ShotsToKill(CrosshairRules::MatchDamage(*Loaded[7],500.f,CrosshairRules::EHitZone::Body)),2);
 return true;
}
#endif
