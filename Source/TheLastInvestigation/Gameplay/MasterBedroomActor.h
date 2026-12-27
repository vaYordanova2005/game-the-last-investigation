#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OpenableActor.h"
#include "MasterBedroomActor.generated.h"

class FRoomBuilder;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UDustMotesComponent;
class AClueActor;
class AKeyPickupActor;

/** The shell the bedroom is fitted into, handed over by Room01 (AInvestigationRoomActor). */
struct FMasterBedroomSetup
{
	float Width = 800.f;
	float Depth = 650.f;
	float Height = 305.f;
	float WallThickness = 20.f;
	/** The door, in the south wall (+Y). */
	float DoorCenterX = 205.f;
	float DoorWidth = 106.f;
	float DoorHeight = 208.f;
	/** The window, in the east wall (+X), centred on Y = 0. */
	float WindowWidth = 280.f;
	float WindowSill = 82.f;
	float WindowTop = 262.f;
};

/**
 * The master bedroom: Room01, the room the detective wakes in and the room the story ends in.
 *
 * It was done over ten or twenty years before the house was shut, and it is the one room that
 * says who the house belonged to. The Victorian shell is kept — the tall sash window on the
 * storm, a plaster cornice — and dressed in white: painted panel mouldings on the walls over a
 * dado rail, a white ceiling with a flush light, dark oak boards. Into it went modern things: a
 * flush door in black satin paint where the panelled one hung (ADoorActor), a king-size bed with
 * a tall upholstered headboard, built-in wardrobes in matte white, a white dresser, a big white
 * television over a floating cabinet, a white armchair by the window turned to the storm. All of
 * it is under an even dust, and nothing in it is broken: life in here simply stopped. It is kept
 * deliberately sparse, with the floor in the middle of the room open, because the story will need
 * that floor later.
 *
 *                        north
 *      +-- nightstand [ BED head ] nightstand ---- dresser ----- plant --+
 *      |                [  bed   ]                  clock over           |
 *  W   |  wardrobes     [  foot  ]                                       |  window
 *  E   |  (west wall,      bench                          wake *         | (east, the
 *  S   |   one open)                                        armchair  ottoman storm)
 *  T   |  suitcase            (hook)                       side table    |
 *      |                                                                 |
 *      +----------- TV over the cabinet ------- MIRROR [door] -----------+
 *                        south (the corridor)
 *
 * Built in Room01's own frame (the actor stands at the room's centre on the floor), so every
 * number in here reads straight off -RoomShotX/Y/Z. The furniture is generated in Blender by
 * Tools/make_bedroom.py, the pictures baked by Tools/make_bedroom_art.py; the floor is Poly
 * Haven's wood_floor, the walls and ceiling painted in bedroom_paint.
 */
UCLASS()
class AMasterBedroomActor : public AActor
{
	GENERATED_BODY()

public:
	AMasterBedroomActor();

	/** Must be called before BeginPlay (deferred spawn). */
	void Configure(const FMasterBedroomSetup& InSetup);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * The hanged man (Tools/make_hanged_man.py): from the hook's rod down to his soles. Shared with
	 * HANG_DROP there; with the rod at 291 his feet hang 38 over the boards.
	 */
	static constexpr float HangedManDrop = 253.f;
	/** The faint light over his head that keeps it a shape in the dark (BuildHangedMan). */
	static constexpr float HangedManRimCandelas = 3.f;
	/** The hook's bend: the shank under the plate, and the bend's radius (BuildHook). */
	static constexpr float HookShankLength = 8.5f;
	static constexpr float HookBendRadius = 5.4f;

	// Shared with Tools/make_bedroom.py.
	static constexpr float BedLength = 216.f;
	static constexpr float BedWidth = 206.f;
	static constexpr float MattressTop = 58.f;
	static constexpr float NightstandTop = 58.f;
	static constexpr float BenchTop = 46.f;
	static constexpr float DresserTop = 84.f;
	static constexpr float MediaHeight = 36.f;
	static constexpr float WardrobeModule = 100.f;
	static constexpr float WardrobeDepth = 62.f;
	static constexpr float WardrobeHeight = 290.f;
	static constexpr float SideTableTop = 56.f;

	/** The painted joinery on the walls. */
	static constexpr float DadoZ = 95.f;
	static constexpr float CorniceDrop = 34.f;
	/** The door's architrave: its width each side of the opening, and its height over the head. */
	static constexpr float DoorCasing = 9.f;
	/**
	 * The window's architrave, which stands outside the storm window's own reveal lining
	 * (AStormWindowActor::RevealLining): its width each side, and the height of the head over it.
	 * The joinery is cut round exactly this, and the wall decals keep off it.
	 */
	static constexpr float WindowCasing = 7.f;
	static constexpr float WindowHead = 5.f;

	/**
	 * How far the pieces backed up to a wall stand off it: clear of the skirting (2.2 proud), the
	 * dado (2.8) and the panel moulding (1.6) that run behind them.
	 */
	static constexpr float NorthWallGap = 3.f;
	static constexpr float MediaWallGap = 2.f;

	/** Where the lantern stands, gone out, when he wakes (world space): on the edge of the bed near
	 *  its foot, on his side. Z is over the mattress by the throw on it (the bedding does not answer a trace). */
	FVector LanternRestSpot() const
	{
		return GetActorTransform().TransformPosition(FVector(BedX + 78.f, -Setup.Depth * 0.5f + Setup.WallThickness * 0.5f + NorthWallGap + BedLength - 30.f, MattressTop + 5.f));
	}

	/** The rod at the bottom of the ceiling hook's bend, in world space: where a rope over it rests. */
	FVector HookRestSpot() const { return GetActorTransform().TransformPosition(HookRestPoint()); }

	// For the finale's second part (AFinaleEndActor).
	/** The middle of the black mirror's glass at the height of a man's eyes, in world space: it leans, so its foot is nearer. */
	FVector MirrorSpot() const { return GetActorTransform().TransformPosition(MirrorSeat() + FVector(0.f, 10.f, 163.f)); }
	float HangedManFaceHeight() const { return HookRestPoint().Z - 83.f; }
	/** Holds him turned this way (his front along the yaw's own +Y) in place of his slow turning. */
	void HoldHangedMan(float Yaw) { HeldHangYaw = Yaw; }

private:
	enum class EWall : uint8 { North, South, East, West };

	// The room's inner faces.
	float WestX() const { return -Setup.Width * 0.5f + Setup.WallThickness * 0.5f; }
	float EastX() const { return Setup.Width * 0.5f - Setup.WallThickness * 0.5f; }
	float NorthY() const { return -Setup.Depth * 0.5f + Setup.WallThickness * 0.5f; }
	float SouthY() const { return Setup.Depth * 0.5f - Setup.WallThickness * 0.5f; }

	// Where the furniture stands, shared between the pieces and what is put on them.
	/** The bed: head to the north wall (its headboard's back NorthWallGap off it), its middle line at X = BedX. */
	static constexpr float BedX = -90.f;
	FVector BedSeat() const { return FVector(BedX, NorthY() + NorthWallGap + BedLength * 0.5f, 0.f); }
	/** The nightstands are 40 deep about their middle. */
	FVector NightstandSeat(int32 Side) const { return FVector(BedX + Side * 144.f, NorthY() + NorthWallGap + 20.f, 0.f); }
	FVector BenchSeat() const { return FVector(BedX, BedSeat().Y + BedLength * 0.5f + 33.f, 0.f); }
	/** The run of built-in wardrobes along the west wall, from WardrobeStartY to the south wall. */
	float WardrobeStartY() const { return SouthY() - WardrobeModule * 4.f; }
	FVector WardrobeSeat(int32 Module) const { return FVector(WestX() + WardrobeDepth * 0.5f, WardrobeStartY() + WardrobeModule * (Module + 0.5f), 0.f); }
	/** Which module stands with its right-hand door open. */
	static constexpr int32 OpenWardrobe = 2;
	/** The dresser is 48 deep about its middle. */
	FVector DresserSeat() const { return FVector(215.f, NorthY() + NorthWallGap + 24.f, 0.f); }
	/** The cabinet (40 deep about its middle) and the television over it, on the south wall, across from the bed. */
	FVector MediaSeat() const { return FVector(BedX, SouthY() - MediaWallGap - 20.f, 30.f); }
	FVector TelevisionSeat() const { return FVector(BedX, SouthY(), 92.f); }
	/** The black mirror leaning on the south wall beside the door. */
	FVector MirrorSeat() const { return FVector(Setup.DoorCenterX - Setup.DoorWidth * 0.5f - 72.f, SouthY() - 18.5f, 0.f); }
	/**
	 * The armchair by the window, turned to the storm, and what stands round it. Seventy further into
	 * the room than it first stood (the user's note): at X 275 the ottoman was up against the
	 * window's panelling and the chair crowded the glass. The group moved together, so every offset
	 * worked out below still holds.
	 */
	FVector ArmchairSeat() const { return FVector(205.f, 40.f, 0.f); }
	static constexpr float ArmchairYaw = -109.f;
	/**
	 * Beside the chair's left arm, clear of it. The chair is 94 wide, its arms out to 47 from its
	 * middle, the table's top 23 across its radius: the table's middle goes 74 out along the
	 * chair's own -X (world (-0.33, -0.95) at this yaw) and 20 forward. At 55 out the table stood
	 * through the arm, and the mug on it in the upholstery.
	 */
	FVector SideTableSeat() const { return FVector(248.f, 103.f, 0.f); }
	/** In front of the chair, square to it, 6 clear of its front (45 out), the ottoman 48 deep. */
	FVector OttomanSeat() const { return FVector(276.f, 15.f, 0.f); }
	FVector PlantSeat() const { return FVector(350.f, -272.f, 0.f); }
	/** The ceiling hook: where it always was, in the middle of the waking view. */
	FVector HookAnchor() const { return FVector(95.f, 60.f, Setup.Height); }
	/** The bottom of the hook's bend: the centre of the rod where a rope hung on it rests. */
	FVector HookRestPoint() const { return HookAnchor() + FVector(0.f, HookBendRadius, -HookShankLength - HookBendRadius); }
	/**
	 * Which way the hanged man faces (his front, local +Y): towards where the detective comes to on
	 * the floor (AInvestigationRoomActor::GetFirstWakeLocation), so he wakes under the face (the
	 * user's call, 2026-12-05; it was his back, yaw 25). The head is lit only by its faint rim light
	 * (lighting channel 2), so from below the bowed face is still a shape in the dark.
	 */
	static constexpr float HangedManYaw = 205.f;

	void CacheMaterials(FRoomBuilder& Build);
	void BuildFloor(FRoomBuilder& Build);
	void BuildWalls(FRoomBuilder& Build);
	void BuildJoinery(FRoomBuilder& Build);
	void BuildCeiling(FRoomBuilder& Build);
	void BuildHook(FRoomBuilder& Build);
	/** The man on the hook: a silhouette in the detective's clothes, in a breath of mist. */
	void BuildHangedMan(FRoomBuilder& Build);
	void BuildBed(FRoomBuilder& Build);
	void BuildWardrobes(FRoomBuilder& Build);
	void BuildDresser(FRoomBuilder& Build);
	void BuildTelevision(FRoomBuilder& Build);
	void BuildMirror(FRoomBuilder& Build);
	void BuildSittingCorner(FRoomBuilder& Build);
	void BuildFloorThings(FRoomBuilder& Build);
	void BuildDamage(FRoomBuilder& Build);
	/** What years shut up do to a room on top of the dust: damp, peeling paint, mould, the plaster down, webs, glass and leaves blown in. */
	void BuildDecay(FRoomBuilder& Build);
	void BuildClues();

	/** Places a generated model and fills its named slots. Never collides; see Blocker. */
	UStaticMeshComponent* Place(FRoomBuilder& Build, const TCHAR* Name, const FVector& Location, const FRotator& Rotation,
		std::initializer_list<TPair<const TCHAR*, UMaterialInterface*>> Slots);
	void Dress(UStaticMeshComponent* Mesh, std::initializer_list<TPair<const TCHAR*, UMaterialInterface*>> Slots) const;
	/** Collision only a walking man meets: the interaction trace and the camera pass through. */
	void Blocker(FRoomBuilder& Build, const FVector& Centre, const FVector& Size, float Yaw);
	/** Dust settled on a flat top: a soft projected bloom, aimed down from four over it. */
	void Dust(FRoomBuilder& Build, const FVector& Top, const FVector2D& Size, float Yaw, float Opacity = 0.4f) const;

	// Wall-space helpers: U runs along a wall (X on north/south, Y on east/west), Z is height, and
	// a wall's normal points into the room.
	float WallFace(EWall Wall) const;
	FVector WallNormal(EWall Wall) const;
	FVector WallPoint(EWall Wall, float U, float Z, float Proud) const;
	/** The yaw that turns a model's local +Y — the way every model here faces — out of a wall. */
	static float FacingYaw(EWall Wall);
	/**
	 * The openings on a wall, as (along, up) rectangles: the bare opening, or with its architrave
	 * (the door's DoorCasing; the window's reveal lining, WindowCasing and WindowHead, down to the
	 * underside of its inner sill).
	 */
	TArray<FBox2D> Openings(EWall Wall, bool bWithArchitrave) const;
	/**
	 * Whether a decal aimed into a wall at (U, Z), of the given full size and roll, would reach an
	 * opening on it, its architrave, or the fifteen kept clear round them (ACellarActor's
	 * DecalHitsDoorway): its rolled footprint against each.
	 */
	bool WallDecalHitsOpening(EWall Wall, float U, float Z, const FVector2D& Size, float Roll) const;
	/**
	 * What stands against a wall within a wall decal's reach, as (along, up) rectangles: the
	 * headboard, the nightstands and what is on them, the dresser and its things, the plant, the
	 * media cabinet, the wardrobe run. Read off the same seats the pieces are placed from. The
	 * canvas, the clock, the television and the mirror take no decals and are not in it.
	 */
	TArray<FBox2D> WallKeepOuts(EWall Wall) const;
	/** WallDecalHitsOpening, or the footprint comes within five of anything in WallKeepOuts. */
	bool WallDecalHitsSomething(EWall Wall, float U, float Z, const FVector2D& Size, float Roll) const;
	/** A straight run of moulding (bedroom_panel_moulding, _dado, _skirting) on a wall, along U or up Z. */
	void Moulding(FRoomBuilder& Build, const TCHAR* Name, EWall Wall, float U, float Z, float Length, bool bVertical);

	AClueActor* SpawnClue(const FVector& LocalLocation, const FRotator& Rotation);

	/** A drawer or cupboard door that opens on E (AOpenableActor), its hinge or closed front at LocalLocation in the room's frame. */
	AOpenableActor* SpawnOpenable(const FVector& LocalLocation, const FRotator& Rotation, const AOpenableActor::FSetup& Args);

	/** One drawer of the nightstands or the dresser: the drawer model on an AOpenableActor sliding out along the front's +Y. */
	AOpenableActor* SpawnDrawer(const TCHAR* Model, const FVector& FrontAt, float Width, float Height, float Slide, FName RequiredKey = NAME_None);

	/** A clue built and placed inside a drawer (or on any leaf), so it moves with it. */
	AClueActor* SpawnClueOn(AOpenableActor* Openable, const FVector& LeafLocation, const FRotator& LeafRotation);

	UPROPERTY(VisibleAnywhere, Category = "Bedroom")
	TObjectPtr<USceneComponent> RoomRoot;

	UPROPERTY(VisibleAnywhere, Category = "Bedroom")
	TObjectPtr<UDustMotesComponent> DustMotes;

	/** Turns the hanged man about the hook (never the root: see the 09-20 door). */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> HangPivot;
	float HangTime = 0.f;
	TOptional<float> HeldHangYaw;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AClueActor>> Clues;

	UPROPERTY()
	TArray<TObjectPtr<AOpenableActor>> Openables;

	UPROPERTY()
	TArray<TObjectPtr<AKeyPickupActor>> Keys;

	/** The dresser drawer that needs the small key; BuildClues puts something in it. */
	UPROPERTY()
	TObjectPtr<AOpenableActor> DresserLockedDrawer;

	/** The nightstands' top drawers: his (Side -1) and hers (Side 1). */
	UPROPERTY()
	TObjectPtr<AOpenableActor> HisTopDrawer;
	UPROPERTY()
	TObjectPtr<AOpenableActor> HerTopDrawer;

	FMasterBedroomSetup Setup;
	FRandomStream Random;

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatWall;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatCeiling;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatFloor;
	/** White paint on the generated models' own UVs (furniture and joinery), and on the builder's boxes. */
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatPaint;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatPaintBox;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatInside;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatUpholstery;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatLinen;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatMattress;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatThrow;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatShirt;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatShirtBlue;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatDress;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatKnit;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatLining;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatRug;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatOak;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatPictures;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatIron;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatGlass;
	/** The glass blown in on the floor: more there than the photographs' glass. */
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatShardGlass;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatWeb;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MatVoid;
	/** Flat colours by name: steel, brass, black glass, the mirror, ceramic, leather. */
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Flats;

	/** A named flat colour from Flats. */
	UMaterialInterface* F(const TCHAR* Name) const;
};
