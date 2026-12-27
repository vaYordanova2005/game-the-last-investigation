#pragma once

#include "CoreMinimal.h"
#include "UObject/GCObject.h"

class AActor;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UDecalComponent;
class UProceduralMeshComponent;
class UPointLightComponent;

/**
 * The finale's house: the same rooms before anything happened to them (dev flag -Restored for
 * now; the transition into it is not decided). While it is on, every builder lays no damage:
 * Stain() and Crack() make nothing and cobwebs are invisible, so the callers still draw every
 * random number and nothing else in a room moves. What decay is geometry (debris, holes, broken
 * glass, the hanged man) each room leaves out itself.
 */
namespace RoomRestore
{
	bool IsActive();
	/** Whether the level being loaded is that house (ARoomGameModeBase::InitGame, before anything is built); -Restored is always. */
	void SetActive(bool bRestored);

	/**
	 * A lit fitting in the finale's house: a warm incandescent point light on Parent (so a swinging
	 * chandelier carries its light), in candelas. Shadowed by default: an unshadowed light is a
	 * light through walls (the 10-05 cellar lesson).
	 */
	UPointLightComponent* Lamp(AActor* Owner, USceneComponent* Parent, const FVector& Location, float Candelas, float Radius, bool bShadows = true);

	/** The glowing bulb or flame of a lit fitting: unlit warm emissive. */
	UMaterialInstanceDynamic* Glow(AActor* Owner, float Intensity = 6.f);
}

/**
 * The surface sets built by Tools/build_art.py from CC0 Poly Haven textures. Each name matches a
 * /Game/Materials/MI_<name> asset, and carries the real-world size the photographed texture covers
 * so geometry of any size can be tiled at a consistent texel density.
 */
struct FRoomSurface
{
	const TCHAR* Set;
	/** Centimetres of world covered by one repeat of the texture. */
	float TexelSizeCm;
};

namespace RoomSurfaces
{
	extern const FRoomSurface Floorboards;
	extern const FRoomSurface Wallpaper;
	/** The wall itself: plaster that has flaked, cracked and been rained through for decades. */
	extern const FRoomSurface Plaster;
	/** What is behind the plaster — brick and coarse render — seen wherever it has come off. */
	extern const FRoomSurface Substrate;
	/** Damp: the dark bloom that spreads from the corners and down from the ceiling line. */
	extern const FRoomSurface Damp;
	extern const FRoomSurface Ceiling;
	extern const FRoomSurface RoughWood;   // door, beams, carpentry
	/** Pale vertical planking. Nothing in Room01 is built from it now — see the skirting note. */
	extern const FRoomSurface PlankWall;
	extern const FRoomSurface Linen;       // paper, book cloth, anything hand-sized
	/**
	 * The same photograph as Linen, tiled nearly three times finer, for the curtains.
	 *
	 * Texel density is solved for the object, and a drape is two metres of one material: at the
	 * honest figure a curtain samples two repeats of the weave over its whole height, which is to
	 * say the threads are a centimetre apart at life size and invisible across a room in the dark.
	 * Cloth is the one surface whose *grain* is the thing being looked at.
	 */
	extern const FRoomSurface Drapery;
	extern const FRoomSurface RustedIron;  // lock, hinges, tools
	/** The stair hall: a chequered entrance floor, panelled wainscot, and marble for the pedestal. */
	extern const FRoomSurface HallTiles;
	extern const FRoomSurface Wainscot;
	extern const FRoomSurface Marble;
	/** The living room: a herringbone floor, the carpet's woven field, and the chimney breast. */
	extern const FRoomSurface Parquet;
	extern const FRoomSurface Carpet;
	extern const FRoomSurface Stone;
	/** Polished, scratched cherry, tinted near black: the grand piano's case. */
	extern const FRoomSurface PianoWood;
	/**
	 * The girl's bedroom, baked by Tools/make_nursery_art.py: a pale pink paper with a cream stripe
	 * and a rosebud sprig, printed over the decrepit wallpaper's own wear; and a small rose print on
	 * the linen weave, at the drapes' repeat, so the curtains' generated UVs fit it as they are.
	 */
	extern const FRoomSurface NurseryWallpaper;
	extern const FRoomSurface FloralFabric;
	/**
	 * The wine cellar: stone-brick walls, the brick barrel vault over its nave, cold stone flags,
	 * the brown leather of the two armchairs, and the near-black oak of the racks and the furniture
	 * (Tools/make_wine_cellar.py lays its models' UVs out in repeats of these sizes).
	 */
	extern const FRoomSurface CellarBrick;
	extern const FRoomSurface VaultBrick;
	extern const FRoomSurface CellarFlags;
	extern const FRoomSurface Leather;
	extern const FRoomSurface DarkOak;
	/**
	 * The master bedroom (Tools/make_bedroom_art.py): smooth white paint on plaster, a fine roller
	 * stipple and nothing coarse, tinted down to whatever colour the paint is (the white walls, the
	 * black door). And the floor's oak boards.
	 */
	extern const FRoomSurface Paint;
	extern const FRoomSurface Oak;
	/**
	 * The bathroom (Tools/make_bathroom_art.py): bevelled white wall tiles in running bond, one
	 * repeat every 60cm; and the floor's hexagon mosaic, whose repeat is 54 x 51.96 (not square:
	 * ABathroomActor writes both counts out), given here by its width.
	 */
	extern const FRoomSurface BathTiles;
	extern const FRoomSurface BathMosaic;
}

/** Imported prop meshes, /Game/Meshes/<name>. Names match Tools/fetch_assets.py's manifest. */
namespace RoomProps
{
	extern const TCHAR* Cabinet;
	extern const TCHAR* Bookshelf;
	extern const TCHAR* ShelfBooks;
	extern const TCHAR* LooseBooks;
	extern const TCHAR* Chair;
	extern const TCHAR* Table;
	extern const TCHAR* WallClock;
	extern const TCHAR* PictureFrame;
	/** Tools/make_lantern.py: the detective's hurricane lantern, and its candle flame. */
	extern const TCHAR* Lantern;
	extern const TCHAR* LanternFlame;
	/** Tools/make_detective_hand.py: his left forearm and hand, closed on the lantern's bail. */
	extern const TCHAR* DetectiveHand;
	extern const TCHAR* Crate;
	/** The corner the detective wakes up in: a bed, and the things that stand around one. */
	extern const TCHAR* Bed;
	extern const TCHAR* Armchair;
	extern const TCHAR* Nightstand;
	/** A press: the tall cupboard in the corner past the head of the bed. */
	extern const TCHAR* Press;
	/** The stair hall. */
	extern const TCHAR* Chandelier;
	extern const TCHAR* Bust;
	extern const TCHAR* Statue;
	extern const TCHAR* LongcaseClock;
	extern const TCHAR* Suitcases;
	extern const TCHAR* CeramicVase;
	extern const TCHAR* BrassVase;
	extern const TCHAR* Candelabra;
	extern const TCHAR* SideTable;
	extern const TCHAR* Console;
	extern const TCHAR* GiltFrame;
	/** The living room. */
	extern const TCHAR* Sofa;
	extern const TCHAR* Settee;
	extern const TCHAR* GreenChair;
	extern const TCHAR* CoffeeTable;
	extern const TCHAR* LampTable;
	extern const TCHAR* Commode;
	extern const TCHAR* MantelClock;
	extern const TCHAR* PhotoFrame;
	extern const TCHAR* PhotoFrameWhite;
	/** Generated in Blender by Tools/make_piano.py, not downloaded: nothing free is a grand piano. */
	extern const TCHAR* GrandPiano;
	extern const TCHAR* PianoBench;
	extern const TCHAR* PianoBenchLid;
	extern const TCHAR* LandscapeFrame;
	extern const TCHAR* OvalFrame;
	extern const TCHAR* OilLamp;
	extern const TCHAR* Vase;
	extern const TCHAR* PorcelainHorse;
	/**
	 * The kitchen. A grey-painted ladder-back authored at life size (64 x 66 x 126), seat at about
	 * 46: goes in unscaled. Faces its local +Y (the back is at -Y), as the other props do.
	 */
	extern const TCHAR* KitchenChair;
	/**
	 * The girl's bedroom. Generated in Blender by Tools/make_nursery.py: every one stands on its
	 * origin, faces its local +Y, and has named material slots (Paint, Inside, Fur, Case...) that
	 * ANurseryActor fills. The wardrobe's right door and the toy chest's lid are separate models
	 * with their origin on the hinge.
	 */
	extern const TCHAR* NurseryBed;
	extern const TCHAR* NurseryNightstand;
	extern const TCHAR* NurseryWardrobe;
	extern const TCHAR* NurseryWardrobeDoor;
	extern const TCHAR* NurseryDesk;
	extern const TCHAR* NurseryChair;
	extern const TCHAR* NurseryBookcase;
	extern const TCHAR* NurseryToyShelf;
	extern const TCHAR* NurseryToyChest;
	extern const TCHAR* NurseryToyChestLid;
	extern const TCHAR* DollHouse;
	extern const TCHAR* Teddy;
	extern const TCHAR* PlushRabbit;
	extern const TCHAR* RagDoll;
	extern const TCHAR* ToyBlock;
	extern const TCHAR* Backpack;
	extern const TCHAR* Headphones;
	extern const TCHAR* Tablet;
	extern const TCHAR* MusicBox;
	extern const TCHAR* MusicBoxLid;
	extern const TCHAR* Sneaker;
	extern const TCHAR* DeskLamp;
	extern const TCHAR* PencilCase;
	extern const TCHAR* Hairbrush;
	extern const TCHAR* HairBow;
	extern const TCHAR* Pajamas;
	extern const TCHAR* Pillow;
	extern const TCHAR* NurseryDresser;
	extern const TCHAR* NurseryTVStand;
	extern const TCHAR* Television;
	extern const TCHAR* Laptop;
	extern const TCHAR* StandingMirror;
	extern const TCHAR* CoatRack;
	/** Hanging clothes. The dress and the cardigan hang from a hanger whose hook top is the origin; the jacket and the scarf from their own loop. */
	extern const TCHAR* SummerDress;
	extern const TCHAR* Cardigan;
	extern const TCHAR* RainJacket;
	extern const TCHAR* Scarf;
	/** And from Poly Haven (CC0). */
	extern const TCHAR* Ukulele;
	extern const TCHAR* AlarmClock;
	extern const TCHAR* WickerBasket;
	/** The wine cellar, from Poly Haven: a barrel, rusted shelving, a storage crate, a lantern. */
	extern const TCHAR* WineBarrel;
	extern const TCHAR* MetalRack;
	extern const TCHAR* StorageCrate;
	extern const TCHAR* CellarLantern;
	/**
	 * And generated in Blender by Tools/make_wine_cellar.py, with named material slots that
	 * AWineCellarActor fills. The vault and the arch are in the room's frame; the racks, bottles and
	 * furniture stand on their origin and face local +Y; wall things have theirs on the wall plane.
	 */
	extern const TCHAR* WineVault;
	extern const TCHAR* WineArch;
	extern const TCHAR* WinePier;
	extern const TCHAR* WineRackBack;
	extern const TCHAR* WineRackSpine;
	/** Four bottlings for the racks: Bordeaux, Burgundy, Bordeaux, Bordeaux, each its own label. */
	extern const TCHAR* WineBottles[4];
	extern const TCHAR* WineBottleOpen;
	extern const TCHAR* WineBottleOpenB;
	extern const TCHAR* WineBottleFull;
	extern const TCHAR* WineBottleBroken;
	extern const TCHAR* WineBottleNeck;
	extern const TCHAR* WineShards;
	extern const TCHAR* WineCork;
	extern const TCHAR* WineGlass;
	extern const TCHAR* WineDecanter;
	extern const TCHAR* WineDecanterStopper;
	extern const TCHAR* WineCrate;
	extern const TCHAR* WineCrateOpen;
	extern const TCHAR* CellarCandlestick;
	extern const TCHAR* CellarChamberstick;
	extern const TCHAR* CellarCorkscrew;
	extern const TCHAR* CellarTable;
	extern const TCHAR* CellarWritingTable;
	extern const TCHAR* CellarArmchair;
	extern const TCHAR* CellarPedestalTable;
	extern const TCHAR* CellarBookshelf;
	extern const TCHAR* CellarWineCabinet;
	extern const TCHAR* CellarCradle;
	extern const TCHAR* CellarTray;
	extern const TCHAR* CellarKeyRack;
	extern const TCHAR* CellarClock;
	extern const TCHAR* CellarCorkBoard;
	extern const TCHAR* CellarPrintFrame;
}

/**
 * Tints used for the few things with no photographed surface of their own — the black under a
 * collapsed floor, glass, standing water, cobweb. Everything else gets a real texture set.
 */
namespace RoomPalette
{
	extern const FLinearColor Photo;
	extern const FLinearColor GlassShard;
	extern const FLinearColor DriedBlood;
	extern const FLinearColor Web;
	extern const FLinearColor Void;
	extern const FLinearColor NightSky;
	extern const FLinearColor Foliage;
	extern const FLinearColor Rain;
	extern const FLinearColor PaintedTrim;
	extern const FLinearColor Lightning;
}

namespace RoomWalls
{
	/**
	 * The rectangle [U0,U1] x [V0,V1] of a wall with every hole in it cut out, as the rectangles
	 * left over. Holes are in the same (along, up) space and may overlap or stand one over another
	 * — the stair hall has the archway from the corridor directly over the front door. The wall is
	 * cut at every hole's edges, and in each strip every hole covering it is removed.
	 */
	TArray<FBox2D> CutAround(TConstArrayView<FBox2D> Holes, float U0, float U1, float V0, float V1);
}

/** Lazily loaded engine basic shapes. All of them are 100uu across, so scale is always Size/100. */
struct FRoomShapes
{
	static UStaticMesh* Cube();
	static UStaticMesh* Cylinder();
	static UStaticMesh* Cone();
	static UStaticMesh* Sphere();
	static UStaticMesh* Plane();

	/** An imported prop mesh by name, or null if the art pipeline has not been run. */
	static UStaticMesh* Prop(const TCHAR* Name);

	/**
	 * Re-instances a placed prop's materials with the master's Tint: how a prop that ships clean
	 * and pale is aged to the house. One slot, or every slot when Slot is INDEX_NONE.
	 */
	static void TintSlots(UStaticMeshComponent* Mesh, const FLinearColor& Tint, int32 Slot = INDEX_NONE);
};

/**
 * What has happened to one pane of glass. Everything here is in the pane's own space: BreakAt is
 * a fraction of the pane, the rest is centimetres and counts.
 */
struct FPaneDamage
{
	/** Where it was hit, as a fraction of the pane. Only used if something radiates from it. */
	FVector2D BreakAt = FVector2D(0.5f, 0.5f);
	/** Radius of the hole knocked out at BreakAt. Zero leaves the pane whole. */
	float HoleRadiusCm = 0.f;
	/** Splits running out from BreakAt. A pane can be starred without losing anything. */
	int32 StarRays = 0;
	/** Splits that wander in from the edges — the ones a house puts in glass without being hit. */
	int32 EdgeCracks = 0;
};

/**
 * Runtime geometry helper. The project is code-first — no editor GUI — so the room is assembled
 * from meshes and tinted primitives at BeginPlay rather than placed by hand. This wraps the
 * NewObject/AttachTo/RegisterComponent dance, the Size-in-world-units convention, and the tiling
 * problem described on Surface() below.
 *
 * Keep one builder alive for a whole build pass: it caches the material instances it creates, and
 * a fresh builder per function would make hundreds of duplicates.
 *
 * An FGCObject because those caches are the builder's own strong references to UObjects, and a
 * plain C++ class cannot hold a UPROPERTY. In practice every instance it hands out is attached to
 * a component almost immediately and kept alive that way, but between creating one and assigning
 * it the only thing referencing it is a bare pointer in a TMap — and a collection landing in that
 * window would leave the cache holding dangling pointers it would go on handing out.
 */
class FRoomBuilder : public FGCObject
{
public:
	FRoomBuilder(AActor* InOwner, USceneComponent* InParent);

	//~ FGCObject
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	virtual FString GetReferencerName() const override { return TEXT("FRoomBuilder"); }
	//~ End FGCObject

	/**
	 * A dynamic instance of a photographed surface set.
	 *
	 * Parts built from this get their tiling fixed up automatically in Add(): a texture shot at
	 * one metre square would otherwise be stretched the length of a four-metre floorboard and
	 * squashed across a twenty-centimetre batten. Add() measures each part, works out how many
	 * repeats it needs, and hands back a cached variant — so the room ends up with a handful of
	 * material instances rather than one per plank.
	 */
	UMaterialInstanceDynamic* Surface(const FRoomSurface& Set, const FLinearColor& Tint = FLinearColor::White, float RoughnessScale = 1.f);

	/**
	 * A photograph baked onto an imported frame's own artwork UVs (Tools/make_living_photos.py): the
	 * set's instance with its tiling at one and no offset, since the model's UVs already cover the
	 * sheet, and the tint the bedroom's pictures use (paler burns out under the lantern).
	 */
	UMaterialInstanceDynamic* Print(const TCHAR* Set);

	/** A plain untextured colour, for water, soot, paint and the black under the floorboards. */
	UMaterialInstanceDynamic* Flat(const FLinearColor& Color, float Roughness = 0.92f, float Metallic = 0.f) const;

	/**
	 * Translucent window glass. The panes are the one surface in the room that has to be seen
	 * *through* — the storm is the scene's second light source and its only view — so they get a
	 * real translucent material rather than the opaque stand-in the rest of the room uses.
	 */
	UMaterialInstanceDynamic* Glass(const FLinearColor& Tint, float Opacity = 0.32f, float Roughness = 0.08f) const;

	/** Unlit glow, for things that are light rather than lit: the lightning bolt outside the window. */
	UMaterialInstanceDynamic* Emissive(const FLinearColor& Tint, float Intensity = 1.f) const;

	/**
	 * A patch of damage projected onto whatever is behind it — damp, soot, blown plaster, the
	 * shadow a picture left on a wall.
	 *
	 * Damage used to be drawn as thin slabs of flat colour laid against the wall, and it read as
	 * exactly that: rectangles. Choosing a better colour cannot fix a rectangle, because what the
	 * eye picks up is the straight edge. A decal's alpha can be any shape, and M_RoomDecal's is a
	 * radial falloff torn apart by world-space noise, so a stain has no straight edge anywhere on
	 * it and no two of them are the same shape.
	 *
	 * SizeUU is the patch's extent on the surface; the decal is aimed along its own +X, so the
	 * rotation is the direction it is projected *in*, not the direction it faces.
	 *
	 * RoughnessScale multiplies the photograph's own roughness, the same as it does on a surface:
	 * at 1 the patch is as matt as the wall it is on, and low enough it is standing water.
	 */
	UDecalComponent* Stain(const FRoomSurface& Set, const FVector& Location, const FRotator& Rotation,
		const FVector2D& SizeUU, const FLinearColor& Tint, float Opacity = 0.85f, float EdgeNoise = 0.9f,
		float RoughnessScale = 1.f);

	/**
	 * A network of fissures, projected the same way. There is no texture behind this one — the
	 * crack is drawn from the contour of a noise field (see M_RoomCrack) — so it never repeats and
	 * never tiles. Sharpness is how fine the split is: high is a hairline, low is a gap.
	 */
	UDecalComponent* Crack(const FVector& Location, const FRotator& Rotation, const FVector2D& SizeUU,
		float Opacity = 1.f, float Sharpness = 26.f);

	/**
	 * Cobweb: a net of filaments drawn the same way the cracks are, on a translucent sheet rather
	 * than projected. A web spanning a ceiling corner is nearly a metre across, and an opaque slab
	 * that size is a sheet of card hanging in the room — which is exactly how it looked.
	 */
	UMaterialInstanceDynamic* Cobweb(const FLinearColor& Tint, float Opacity = 0.55f, float Sharpness = 11.f);

	/**
	 * The fracture on a struck pane: a translucent sheet laid over the glass, carrying the crack
	 * map that Tools/make_glass_crack.py bakes.
	 *
	 * Neither assembled nor drawn in the material, and both were tried. Assembled, a crack is a
	 * heap of sticks: a bar has to be thick enough to render, and anything thick enough to render
	 * shows its side from everywhere but dead ahead, has two square ends, and keeps one width the
	 * whole way. Drawn from a noise contour — the trick the wall cracks and the cobwebs use — it
	 * is a scribble, because the contour of a smooth field is a smooth meandering curve that loops
	 * and doubles back and has no idea where the stone hit.
	 *
	 * A fracture is very nearly straight lines out of one point, kinking, forking, dying, tied
	 * together by short chords. A generator can lay that out and a material graph cannot, so it is
	 * baked, and what is left here are the things a texture cannot know: the tint, how far the
	 * splits have opened, and how they take the light.
	 *
	 * The sheet must be SQUARE and centred on the impact. The map covers a square patch of glass,
	 * so that the star lands on a pane of any proportion without coming out elliptical.
	 */
	UMaterialInstanceDynamic* GlassCrack(const FLinearColor& Tint, float Opacity = 0.95f,
		float Haze = 0.07f, float Roughness = 0.16f);

	UStaticMeshComponent* Add(UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& SizeUU, UMaterialInterface* Mat, bool bBlockingCollision = true);

	/**
	 * Places an imported prop. DesiredHeightCm scales the mesh so it stands that tall in the world;
	 * pass 0 to keep its authored size. Sizing from the mesh's own bounds sidesteps the usual FBX
	 * unit mess — it does not matter whether the model was authored in metres or centimetres, a
	 * chair asked to be 95cm tall is 95cm tall.
	 */
	UStaticMeshComponent* Prop(const TCHAR* Name, const FVector& Location, const FRotator& Rotation, float DesiredHeightCm = 0.f, bool bBlockingCollision = true);

	/**
	 * Places an imported prop by its own bounding box rather than by its pivot: Seat is where the
	 * middle of the prop's footprint goes, and the bottom of the prop rests on Seat.Z.
	 *
	 * Prop() puts the mesh's origin at the location it is given, which is only the same thing as
	 * putting the *prop* there if whoever exported it left the origin in the middle of the floor
	 * of the model. Several of these assets did not. book_encyclopedia_set_01 has its origin at
	 * one end of the row — the books run from the origin fifty-five centimetres off to one side —
	 * so a row asked to stand in the middle of a shelf stood with the shelf at one end of it and
	 * the rest of it out in the air, and a row asked to lie on the floor rotated about that same
	 * far corner and went through the boards. Numbers tuned by eye cannot fix that, because the
	 * offset is a different direction for every rotation.
	 */
	UStaticMeshComponent* PropSeated(const TCHAR* Name, const FVector& Seat, const FRotator& Rotation, float DesiredHeightCm = 0.f, bool bBlockingCollision = true);

	/**
	 * A piece of cloth lying over something: a sheet on a bed, a dust cover over a chair.
	 *
	 * Generated rather than assembled, for the same reason the curtains are. Cloth laid over a
	 * shape is a continuous surface that sags between what holds it up and falls away over the
	 * edges, and neither of those is a thing a primitive has: a box is a slab with four corners,
	 * and a heap of squashed spheres — which is the other obvious way to do a thrown-back quilt —
	 * comes out as a clutch of eggs, because each one closes its own outline.
	 *
	 * The surface is a grid in the part's own XY plane, lifted by layered noise (Rumple) and
	 * pulled down near its boundary (EdgeFall) so that the cloth goes over the side of whatever it
	 * is on. The outline is eaten into by the same kind of noise the drapes use, so the hem is
	 * ragged and there are holes in it — a quilt that has been in this house as long as the house
	 * has been shut is not hemmed any more.
	 *
	 * Both faces are generated: M_RoomSurface is single-sided, and the underside of a quilt
	 * hanging over the edge of a bed is half of what is seen of it.
	 *
	 * bWorn = false keeps the outline whole: no frayed hem and no holes. The outline is cut on
	 * the grid, so on a large piece (a carpet, where the step is several centimetres) or where
	 * the edge falls steeply (a sheet over a chair, where one row spans a hand's height) the
	 * ragged edge comes out as a staircase.
	 */
	UProceduralMeshComponent* Cloth(const FVector& Centre, const FRotator& Facing, const FVector2D& SizeUU,
		float Rumple, float EdgeFall, int32 Seed, UMaterialInterface* Mat, float TexelSizeCm = 34.f, bool bWorn = true);

	/**
	 * A pane of glass with a hole smashed through it.
	 *
	 * The rectangle is kept — the edges of a pane are held in the rebate and that is where glass
	 * survives — and what is removed is a blob around the break point whose radius wanders with
	 * the angle, plus a few narrow wedges running further out from it, which are the splits that
	 * opened and let a piece drop. So the remaining glass is a ragged border with a jagged hole in
	 * the middle of it, which is what a smashed window actually is.
	 *
	 * This cannot be assembled out of boxes. Every arrangement of rectangles around an opening
	 * leaves the opening with straight inner edges, and the straight edge is the entire tell: a
	 * pane that has been hit has no straight line anywhere on it except the four the frame holds.
	 *
	 * The plate is built in the part's own XY plane with Z as its thickness, so a window pane
	 * wants a Facing of (90, 0, 0): that puts local X up the wall, local Y across it and the
	 * plate's normal into the room.
	 *
	 * SplitMat decides what a crack *is*. Left null, every split is cut out of the sheet and reads
	 * as a dark line, because a gap shows whatever is behind the glass. Given a material, the
	 * splits are drawn instead — a thin bar along each leg, in the plane of the pane — and a
	 * polished groove in glass takes a highlight along its whole length and glints white, which is
	 * what a crack in a lit pane actually does. The hole is cut either way.
	 */
	UProceduralMeshComponent* Pane(const FVector& Centre, const FRotator& Facing, const FVector2D& SizeUU,
		const FPaneDamage& Damage, int32 Seed, UMaterialInterface* Mat, UMaterialInterface* SplitMat = nullptr);

	/**
	 * A surface of revolution about local Z: a bowl, a crock, a jug. Every one of those built as a
	 * cylinder is a solid drum with a lid on it, because a cylinder has no inside, no lip and no
	 * belly, and those are the three things that say a vessel.
	 *
	 * Profile is (radius, height) pairs walked once, in order: from the axis under the foot, out
	 * and up the outside, over the rim, and down the inside back to the axis. The shading normal
	 * of each point is taken from the segments either side of it; repeat a point to put a hard
	 * edge there. Both windings are emitted and the normal is forced, as for the cloth.
	 *
	 * The UVs are in repeats of TexelSizeCm, and like Cloth the instance's own tiling is reset, so
	 * Mat wants to be an instance nothing else draws with.
	 */
	UProceduralMeshComponent* Lathe(const FVector& Base, const FRotator& Rotation, const TArray<FVector2D>& Profile,
		int32 Segments, UMaterialInterface* Mat, float TexelSizeCm = 34.f);

	UStaticMeshComponent* Box(const FVector& Location, const FRotator& Rotation, const FVector& SizeUU, UMaterialInterface* Mat, bool bBlockingCollision = true);
	UStaticMeshComponent* Cyl(const FVector& Location, const FRotator& Rotation, const FVector& SizeUU, UMaterialInterface* Mat, bool bBlockingCollision = true);
	UStaticMeshComponent* Sph(const FVector& Location, float Diameter, UMaterialInterface* Mat, bool bBlockingCollision = false);

	/**
	 * A stain/mark: a paper-thin slab laid flat against a surface. Never collides, so it cannot
	 * catch the interaction trace, and is pushed a fraction off the surface to avoid z-fighting.
	 */
	UStaticMeshComponent* Mark(const FVector& Location, const FRotator& Rotation, const FVector2D& SizeUU, UMaterialInterface* Mat);

	UInstancedStaticMeshComponent* Instances(UStaticMesh* Mesh, UMaterialInterface* Mat);

	/**
	 * A wall sconce with a candle in it. WallPoint is on the wall's face at the height of the
	 * backplate's middle; Yaw turns local +X out of the wall.
	 *
	 * Built as one piece because the house has several and every one of them was coming out as a
	 * plate, a stick and a disc with a candle floating over it: nothing joined anything. A sconce
	 * is a cast backplate, an arm that leaves it horizontally and curves up into the drip pan, a
	 * socket the candle actually stands in, and the wax that ran down it and pooled.
	 */
	void Sconce(const FVector& WallPoint, float Yaw, float CandleLength, UMaterialInterface* Brass, UMaterialInterface* Wax, UMaterialInterface* Wick);

	USceneComponent* Parent() const { return ParentComponent; }

private:
	/**
	 * Returns the variant of Mat tiled for a part of this size and cut from a particular corner of
	 * the photograph, creating and caching it if needed. The location decides the crop, so two
	 * neighbouring strips of wallpaper are never the same piece of wallpaper.
	 */
	UMaterialInterface* ResolveTiling(UMaterialInterface* Mat, const FVector& SizeUU, const FVector& Location);

	/**
	 * What a handed-out surface instance was made from. Kept because a dynamic instance cannot be
	 * the parent of another dynamic instance — UE only accepts Materials and MaterialInstance
	 * *Constants* as parents — so every per-size tiling variant has to be built from the original
	 * asset again, with the tint and roughness re-applied on top.
	 */
	struct FSurfaceOrigin
	{
		TObjectPtr<UMaterialInterface> Asset = nullptr;
		FLinearColor Tint = FLinearColor::White;
		float RoughnessScale = 1.f;
		float TexelSizeCm = 100.f;
	};

	AActor* Owner = nullptr;
	USceneComponent* ParentComponent = nullptr;

	/** Shared by Stain() and Crack(): the decal component itself, aimed and sized. */
	UDecalComponent* AddDecal(UMaterialInterface* Mat, const FVector& Location, const FRotator& Rotation, const FVector2D& SizeUU);

	/** Base instance per surface set + tint, and the per-size variants derived from them. */
	TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> SurfaceCache;
	TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> TilingCache;
	TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> DecalCache;
	TMap<UMaterialInterface*, FSurfaceOrigin> SurfaceOrigins;

	/**
	 * This builder's origin for Mat, falling back to the process-wide registry so a surface made
	 * by one builder still tiles when it is handed to another (clue bodies, the curtains).
	 */
	const FSurfaceOrigin* FindOrigin(UMaterialInterface* Mat);

	/** Records Mat in this builder and in the shared registry. */
	void RegisterOrigin(UMaterialInterface* Mat, const FSurfaceOrigin& Origin);
};
