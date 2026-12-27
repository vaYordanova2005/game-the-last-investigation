#include "RoomBuildLibrary.h"
#include "GameFramework/Actor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DecalComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "Engine/Texture.h"
#include "UObject/UObjectGlobals.h"
#include "Algo/Sort.h"
#include "Misc/CommandLine.h"
#include "Components/PointLightComponent.h"

namespace
{
	bool bRestoredLevel = false;
}

bool RoomRestore::IsActive()
{
	static const bool bAlways = FParse::Param(FCommandLine::Get(), TEXT("Restored"));
	return bAlways || bRestoredLevel;
}

void RoomRestore::SetActive(bool bRestored)
{
	bRestoredLevel = bRestored;
}

UPointLightComponent* RoomRestore::Lamp(AActor* Owner, USceneComponent* Parent, const FVector& Location, float Candelas, float Radius, bool bShadows)
{
	if (!Owner || !Parent)
	{
		return nullptr;
	}
	UPointLightComponent* Light = NewObject<UPointLightComponent>(Owner);
	Light->SetMobility(EComponentMobility::Movable);
	Light->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
	Light->SetRelativeLocation(Location);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Candelas);
	Light->SetAttenuationRadius(Radius);
	Light->SetSourceRadius(4.f);
	// A tungsten bulb behind a warm shade: about 2700K.
	Light->SetLightColor(FLinearColor(1.f, 0.74f, 0.48f));
	Light->SetCastShadows(bShadows);
	Light->SetVolumetricScatteringIntensity(0.12f);
	Light->RegisterComponent();
	Owner->AddInstanceComponent(Light);
	return Light;
}

UMaterialInstanceDynamic* RoomRestore::Glow(AActor* Owner, float Intensity)
{
	FRoomBuilder Build(Owner, Owner ? Owner->GetRootComponent() : nullptr);
	return Build.Emissive(FLinearColor(1.f, 0.72f, 0.42f), Intensity);
}

namespace RoomSurfaces
{
	// TexelSizeCm is how much world a single repeat of the photograph covers. Poly Haven shoots
	// most of its library at one or two metres square; these are the values that make the grain
	// read at life size in a room modelled in centimetres.
	const FRoomSurface Floorboards{ TEXT("old_wooden_floor_02"), 190.f };
	const FRoomSurface Wallpaper{ TEXT("decrepit_wallpaper"), 160.f };
	// clay_plaster was here and was the reason the walls looked untextured: it is a smooth modern
	// finish, and flat it is very nearly a single brown colour. These three carry their damage in
	// the photograph, which is the only place damage survives being seen up close.
	//
	// The three of them tile at roughly a metre, not at the two metres the library was shot at.
	// Two metres is the honest figure and it looks wrong: the wall the player stands in front of
	// reads beautifully, and the far wall — the same material, four metres wide, so two repeats
	// across the whole of it — goes smooth and empty, because its finest detail is a metre across
	// and a metre across at three metres away is nothing. Tiling twice as fine makes the far wall
	// carry the same crazing as the near one, at the cost of a repeat the eye has to be looking
	// for to find, in a room where the damage on top of the plaster never repeats at all.
	const FRoomSurface Plaster{ TEXT("cracked_concrete_wall"), 104.f };
	const FRoomSurface Substrate{ TEXT("damaged_plaster"), 130.f };
	const FRoomSurface Damp{ TEXT("plastered_stone_wall"), 118.f };
	const FRoomSurface Ceiling{ TEXT("ceiling_interior"), 200.f };
	const FRoomSurface RoughWood{ TEXT("weathered_brown_planks"), 150.f };
	const FRoomSurface PlankWall{ TEXT("raw_plank_wall"), 150.f };
	const FRoomSurface Linen{ TEXT("rough_linen"), 90.f };
	const FRoomSurface Drapery{ TEXT("rough_linen"), 34.f };
	const FRoomSurface RustedIron{ TEXT("green_metal_rust"), 110.f };
	// Shot at two metres; ten tiles across it, so a tile is twenty centimetres, as they were.
	const FRoomSurface HallTiles{ TEXT("checkered_pavement_tiles"), 200.f };
	const FRoomSurface Wainscot{ TEXT("dark_paneled_wood"), 140.f };
	const FRoomSurface Marble{ TEXT("marble_01"), 150.f };
	// Shot at 3.4 metres; a little finer than that, so the blocks are the size of real parquet
	// blocks rather than of the photograph's.
	const FRoomSurface Parquet{ TEXT("herringbone_parquet"), 260.f };
	// A jacquard shot at under 30cm, blown up three times: the pattern of a carpet is bigger than
	// the pattern of an upholstery cloth, and at life size the weave is invisible from standing.
	const FRoomSurface Carpet{ TEXT("floral_jacquard"), 90.f };
	// Shot at two metres: courses about forty centimetres high, which is dressed stone.
	const FRoomSurface Stone{ TEXT("medieval_blocks_03"), 170.f };
	const FRoomSurface PianoWood{ TEXT("lacquered_cherry_wood"), 120.f };
	// The paper's stripes are 20cm apart at 160, a wallpaper's honest repeat; the fabric matches
	// Drapery's 34, which the generated curtains' and bedding's UVs are laid out in.
	const FRoomSurface NurseryWallpaper{ TEXT("nursery_wallpaper"), 160.f };
	const FRoomSurface FloralFabric{ TEXT("floral_fabric"), 34.f };
	// The wine cellar. Each at the size Poly Haven shot it at.
	const FRoomSurface CellarBrick{ TEXT("castle_brick_01"), 150.f };
	const FRoomSurface VaultBrick{ TEXT("medieval_red_brick"), 200.f };
	const FRoomSurface CellarFlags{ TEXT("large_floor_tiles_02"), 300.f };
	const FRoomSurface Leather{ TEXT("brown_leather"), 40.f };
	const FRoomSurface DarkOak{ TEXT("black_oak_veneer"), 100.f };
	// One repeat every 120cm; Poly Haven's wood_floor at the 170cm it was shot at, boards along V.
	const FRoomSurface Paint{ TEXT("bedroom_paint"), 120.f };
	const FRoomSurface Oak{ TEXT("wood_floor"), 170.f };
	const FRoomSurface BathTiles{ TEXT("bathroom_tiles"), 60.f };
	const FRoomSurface BathMosaic{ TEXT("bathroom_mosaic"), 54.f };
}

namespace RoomProps
{
	const TCHAR* Cabinet = TEXT("vintage_cabinet_01");
	const TCHAR* Bookshelf = TEXT("wooden_bookshelf_worn");
	const TCHAR* ShelfBooks = TEXT("book_encyclopedia_set_01");
	const TCHAR* LooseBooks = TEXT("decorative_book_set_01");
	const TCHAR* Chair = TEXT("WoodenChair_01");
	const TCHAR* Table = TEXT("WoodenTable_01");
	const TCHAR* WallClock = TEXT("wall_clock");
	const TCHAR* PictureFrame = TEXT("hanging_picture_frame_01");
	const TCHAR* Lantern = TEXT("detective_lantern");
	const TCHAR* LanternFlame = TEXT("detective_lantern_flame");
	const TCHAR* DetectiveHand = TEXT("detective_hand");
	const TCHAR* Crate = TEXT("wooden_crate_01");
	const TCHAR* Bed = TEXT("GothicBed_01");
	const TCHAR* Armchair = TEXT("ArmChair_01");
	const TCHAR* Nightstand = TEXT("ClassicNightstand_01");
	const TCHAR* Press = TEXT("GothicCabinet_01");
	const TCHAR* Chandelier = TEXT("Chandelier_03");
	const TCHAR* Bust = TEXT("marble_bust_01");
	const TCHAR* Statue = TEXT("gothic_statue");
	const TCHAR* LongcaseClock = TEXT("vintage_grandfather_clock_01");
	const TCHAR* Suitcases = TEXT("vintage_suitcase");
	const TCHAR* CeramicVase = TEXT("antique_ceramic_vase_01");
	const TCHAR* BrassVase = TEXT("brass_vase_01");
	const TCHAR* Candelabra = TEXT("brass_candleholders");
	const TCHAR* SideTable = TEXT("side_table_tall_01");
	const TCHAR* Console = TEXT("ClassicConsole_01");
	const TCHAR* GiltFrame = TEXT("fancy_picture_frame_02");
	const TCHAR* Sofa = TEXT("sofa_03");
	const TCHAR* Settee = TEXT("Sofa_01");
	const TCHAR* GreenChair = TEXT("GreenChair_01");
	const TCHAR* CoffeeTable = TEXT("gothic_coffee_table");
	const TCHAR* LampTable = TEXT("round_wooden_table_01");
	const TCHAR* Commode = TEXT("GothicCommode_01");
	const TCHAR* MantelClock = TEXT("mantel_clock_01");
	const TCHAR* PhotoFrame = TEXT("standing_picture_frame_01");
	const TCHAR* PhotoFrameWhite = TEXT("standing_picture_frame_02");
	const TCHAR* GrandPiano = TEXT("grand_piano");
	const TCHAR* PianoBench = TEXT("piano_bench");
	const TCHAR* PianoBenchLid = TEXT("piano_bench_lid");
	const TCHAR* LandscapeFrame = TEXT("fancy_picture_frame_01");
	const TCHAR* OvalFrame = TEXT("hanging_picture_frame_03");
	const TCHAR* OilLamp = TEXT("vintage_oil_lamp");
	const TCHAR* Vase = TEXT("ceramic_vase_01");
	const TCHAR* PorcelainHorse = TEXT("horse_statue_01");
	const TCHAR* KitchenChair = TEXT("painted_wooden_chair_02");
	const TCHAR* NurseryBed = TEXT("nursery_bed");
	const TCHAR* NurseryNightstand = TEXT("nursery_nightstand");
	const TCHAR* NurseryWardrobe = TEXT("nursery_wardrobe");
	const TCHAR* NurseryWardrobeDoor = TEXT("nursery_wardrobe_door");
	const TCHAR* NurseryDesk = TEXT("nursery_desk");
	const TCHAR* NurseryChair = TEXT("nursery_chair");
	const TCHAR* NurseryBookcase = TEXT("nursery_bookcase");
	const TCHAR* NurseryToyShelf = TEXT("nursery_toyshelf");
	const TCHAR* NurseryToyChest = TEXT("nursery_toychest");
	const TCHAR* NurseryToyChestLid = TEXT("nursery_toychest_lid");
	const TCHAR* DollHouse = TEXT("nursery_dollhouse");
	const TCHAR* Teddy = TEXT("toy_teddy");
	const TCHAR* PlushRabbit = TEXT("toy_rabbit");
	const TCHAR* RagDoll = TEXT("toy_ragdoll");
	const TCHAR* ToyBlock = TEXT("toy_block");
	const TCHAR* Backpack = TEXT("girl_backpack");
	const TCHAR* Headphones = TEXT("girl_headphones");
	const TCHAR* Tablet = TEXT("girl_tablet");
	const TCHAR* MusicBox = TEXT("girl_musicbox");
	const TCHAR* MusicBoxLid = TEXT("girl_musicbox_lid");
	const TCHAR* Sneaker = TEXT("girl_sneaker");
	const TCHAR* DeskLamp = TEXT("girl_desklamp");
	const TCHAR* PencilCase = TEXT("girl_pencilcase");
	const TCHAR* Hairbrush = TEXT("girl_hairbrush");
	const TCHAR* HairBow = TEXT("girl_hairbow");
	const TCHAR* Pajamas = TEXT("girl_pajamas");
	const TCHAR* Pillow = TEXT("girl_pillow");
	const TCHAR* NurseryDresser = TEXT("nursery_dresser");
	const TCHAR* NurseryTVStand = TEXT("nursery_tvstand");
	const TCHAR* Television = TEXT("girl_tv");
	const TCHAR* Laptop = TEXT("girl_laptop");
	const TCHAR* StandingMirror = TEXT("girl_mirror");
	const TCHAR* CoatRack = TEXT("nursery_coatrack");
	const TCHAR* SummerDress = TEXT("girl_dress");
	const TCHAR* Cardigan = TEXT("girl_cardigan");
	const TCHAR* RainJacket = TEXT("girl_jacket");
	const TCHAR* Scarf = TEXT("girl_scarf");
	const TCHAR* Ukulele = TEXT("Ukulele_01");
	const TCHAR* AlarmClock = TEXT("alarm_clock_01");
	const TCHAR* WickerBasket = TEXT("wicker_basket_02");
	const TCHAR* WineBarrel = TEXT("wine_barrel_01");
	const TCHAR* MetalRack = TEXT("worn_metal_rack");
	const TCHAR* StorageCrate = TEXT("wooden_crate_02");
	const TCHAR* CellarLantern = TEXT("wooden_lantern_01");
	const TCHAR* WineVault = TEXT("wine_vault");
	const TCHAR* WineArch = TEXT("wine_arch");
	const TCHAR* WinePier = TEXT("wine_pier");
	const TCHAR* WineRackBack = TEXT("wine_rack_back");
	const TCHAR* WineRackSpine = TEXT("wine_rack_spine");
	const TCHAR* WineBottles[4] = { TEXT("wine_bottle_a"), TEXT("wine_bottle_b"), TEXT("wine_bottle_c"), TEXT("wine_bottle_d") };
	const TCHAR* WineBottleOpen = TEXT("wine_bottle_open");
	const TCHAR* WineBottleOpenB = TEXT("wine_bottle_open_b");
	const TCHAR* WineBottleFull = TEXT("wine_bottle_full");
	const TCHAR* WineBottleBroken = TEXT("wine_bottle_broken");
	const TCHAR* WineBottleNeck = TEXT("wine_bottle_neck");
	const TCHAR* WineShards = TEXT("wine_shards");
	const TCHAR* WineCork = TEXT("wine_cork");
	const TCHAR* WineGlass = TEXT("wine_glass");
	const TCHAR* WineDecanter = TEXT("wine_decanter");
	const TCHAR* WineDecanterStopper = TEXT("wine_decanter_stopper");
	const TCHAR* WineCrate = TEXT("wine_crate");
	const TCHAR* WineCrateOpen = TEXT("wine_crate_open");
	const TCHAR* CellarCandlestick = TEXT("cellar_candlestick");
	const TCHAR* CellarChamberstick = TEXT("cellar_chamberstick");
	const TCHAR* CellarCorkscrew = TEXT("cellar_corkscrew");
	const TCHAR* CellarTable = TEXT("cellar_table");
	const TCHAR* CellarWritingTable = TEXT("cellar_writing_table");
	const TCHAR* CellarArmchair = TEXT("cellar_armchair");
	const TCHAR* CellarPedestalTable = TEXT("cellar_pedestal_table");
	const TCHAR* CellarBookshelf = TEXT("cellar_bookshelf");
	const TCHAR* CellarWineCabinet = TEXT("cellar_wine_cabinet");
	const TCHAR* CellarCradle = TEXT("cellar_cradle");
	const TCHAR* CellarTray = TEXT("cellar_tray");
	const TCHAR* CellarKeyRack = TEXT("cellar_key_rack");
	const TCHAR* CellarClock = TEXT("cellar_clock");
	const TCHAR* CellarCorkBoard = TEXT("cellar_cork_board");
	const TCHAR* CellarPrintFrame = TEXT("cellar_print_frame");
}

namespace RoomPalette
{
	// Final display-space values, kept dark: nothing in a house that has been shut for decades is
	// bright, and a lantern lighting a high-albedo surface reads as daylight.
	// Paper used to be here and is not a flat tint any more: it is carried on the linen
	// photograph, which means its colour is a tint on a photograph and belongs with the other
	// surface tints in ARoomDressingActor.
	// A photographic print that has been face down on a wet floor since the sixties. The old value
	// was near-neutral and half again brighter than the plaster, so the one photograph in the room
	// — a clue, a thing the detective is supposed to pick out of the debris — lay on the boards as
	// a pale grey card. Prints do not go grey as they rot, they go brown.
	const FLinearColor Photo(0.118f, 0.086f, 0.062f);
	const FLinearColor GlassShard(0.130f, 0.150f, 0.158f);
	const FLinearColor DriedBlood(0.062f, 0.026f, 0.020f);
	const FLinearColor Web(0.320f, 0.310f, 0.290f);
	const FLinearColor Void(0.004f, 0.004f, 0.004f);
	const FLinearColor NightSky(0.012f, 0.016f, 0.026f);
	const FLinearColor Foliage(0.018f, 0.022f, 0.018f);
	const FLinearColor Rain(0.130f, 0.150f, 0.180f);
	// Old lead-white paint on the window joinery and the door: the palest thing in the room, and
	// still only a quarter albedo — a century of smoke has been into it.
	const FLinearColor PaintedTrim(0.150f, 0.152f, 0.144f);
	const FLinearColor Lightning(0.78f, 0.86f, 1.000f);
}

TArray<FBox2D> RoomWalls::CutAround(TConstArrayView<FBox2D> Holes, float U0, float U1, float V0, float V1)
{
	TArray<const FBox2D*> Hits;
	TArray<float> Cuts = { U0, U1 };
	for (const FBox2D& Hole : Holes)
	{
		if (Hole.Max.X > U0 && Hole.Min.X < U1 && Hole.Max.Y > V0 && Hole.Min.Y < V1)
		{
			Hits.Add(&Hole);
			Cuts.Add(FMath::Clamp(Hole.Min.X, U0, U1));
			Cuts.Add(FMath::Clamp(Hole.Max.X, U0, U1));
		}
	}
	Cuts.Sort();

	TArray<FBox2D> Pieces;
	for (int32 i = 0; i + 1 < Cuts.Num(); ++i)
	{
		const float A = Cuts[i];
		const float B = Cuts[i + 1];
		if (B - A < 0.01f)
		{
			continue;
		}
		const float Mid = (A + B) * 0.5f;

		// The holes over this strip, bottom to top, and the wall left between them.
		TArray<FVector2D> Spans;
		for (const FBox2D* Hole : Hits)
		{
			if (Mid > Hole->Min.X && Mid < Hole->Max.X)
			{
				Spans.Add(FVector2D(FMath::Max(V0, Hole->Min.Y), FMath::Min(V1, Hole->Max.Y)));
			}
		}
		Spans.Sort([](const FVector2D& L, const FVector2D& R) { return L.X < R.X; });
		float Cursor = V0;
		for (const FVector2D& Span : Spans)
		{
			if (Span.X > Cursor)
			{
				Pieces.Add(FBox2D(FVector2D(A, Cursor), FVector2D(B, Span.X)));
			}
			Cursor = FMath::Max(Cursor, Span.Y);
		}
		if (Cursor < V1)
		{
			Pieces.Add(FBox2D(FVector2D(A, Cursor), FVector2D(B, V1)));
		}
	}
	return Pieces;
}

namespace
{
	/**
	 * The loaders below cache in function statics, and a static is invisible to the garbage
	 * collector. In the editor RF_Standalone keeps engine content alive anyway; in a packaged build
	 * it does not, so the first level unload would collect the mesh and leave the cache dangling.
	 * Rooted rather than held by a static TStrongObjectPtr, whose destructor would run after the
	 * UObject system has already shut down.
	 */
	template <typename T>
	T* Rooted(T* Object)
	{
		if (Object)
		{
			Object->AddToRoot();
		}
		return Object;
	}

	UStaticMesh* LoadBasicShape(const TCHAR* Path)
	{
		return Rooted(LoadObject<UStaticMesh>(nullptr, Path));
	}

	UMaterialInterface* LoadFlatBaseMaterial()
	{
		// Loaded by name, never taken from a mesh's own material slot: /Engine/BasicShapes/Cube
		// ships with a WorldGridMaterial assigned, and tinting that gives a tinted checkerboard.
		static UMaterialInterface* Base = Rooted(LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
		return Base;
	}

	/**
	 * Restates a material instance asset's texture parameters on a dynamic instance made from it.
	 *
	 * In principle a dynamic instance inherits its parent's overrides, and reading them back
	 * confirms it does — GetTextureParameterValue returns the right texture. What it does not do
	 * is reach the renderer: a dynamic instance created from a MaterialInstanceConstant draws with
	 * the *master's* default textures, which is why every wall in this room came out wearing
	 * DefaultDiffuse's checkerboard while props with the same materials assigned straight to the
	 * mesh looked correct. Setting each texture explicitly on the instance fixes it.
	 */
	void CopyTextureParameters(UMaterialInterface* From, UMaterialInstanceDynamic* To)
	{
		if (!From || !To)
		{
			return;
		}

		static const TCHAR* TextureParameters[] = { TEXT("BaseColorMap"), TEXT("NormalMap"), TEXT("ARMMap"), TEXT("OpacityMap") };
		for (const TCHAR* ParameterName : TextureParameters)
		{
			UTexture* Texture = nullptr;
			if (From->GetTextureParameterValue(FMaterialParameterInfo(ParameterName), Texture) && Texture)
			{
				To->SetTextureParameterValue(ParameterName, Texture);
			}
		}
	}

	/** The two largest dimensions of a part — the face a texture actually reads on. */
	void LargestTwoAxes(const FVector& SizeUU, float& OutU, float& OutV)
	{
		float Axes[3] = { FMath::Abs(SizeUU.X), FMath::Abs(SizeUU.Y), FMath::Abs(SizeUU.Z) };
		Algo::Sort(Axes);
		OutU = Axes[2];
		OutV = Axes[1];
	}
}

UStaticMesh* FRoomShapes::Cube()
{
	static UStaticMesh* Mesh = LoadBasicShape(TEXT("/Engine/BasicShapes/Cube.Cube"));
	return Mesh;
}

UStaticMesh* FRoomShapes::Cylinder()
{
	static UStaticMesh* Mesh = LoadBasicShape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	return Mesh;
}

UStaticMesh* FRoomShapes::Cone()
{
	static UStaticMesh* Mesh = LoadBasicShape(TEXT("/Engine/BasicShapes/Cone.Cone"));
	return Mesh;
}

UStaticMesh* FRoomShapes::Sphere()
{
	static UStaticMesh* Mesh = LoadBasicShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	return Mesh;
}

UStaticMesh* FRoomShapes::Plane()
{
	static UStaticMesh* Mesh = LoadBasicShape(TEXT("/Engine/BasicShapes/Plane.Plane"));
	return Mesh;
}

void FRoomShapes::TintSlots(UStaticMeshComponent* Mesh, const FLinearColor& Tint, int32 Slot)
{
	if (!Mesh)
	{
		return;
	}
	const int32 First = Slot == INDEX_NONE ? 0 : Slot;
	const int32 Last = Slot == INDEX_NONE ? Mesh->GetNumMaterials() - 1 : Slot;
	for (int32 Index = First; Index <= Last; ++Index)
	{
		if (UMaterialInterface* Source = Mesh->GetMaterial(Index))
		{
			if (UMaterialInstanceDynamic* Aged = UMaterialInstanceDynamic::Create(Source, Mesh))
			{
				Aged->SetVectorParameterValue(TEXT("Tint"), Tint);
				Mesh->SetMaterial(Index, Aged);
			}
		}
	}
}

UStaticMesh* FRoomShapes::Prop(const TCHAR* Name)
{
	if (!Name)
	{
		return nullptr;
	}

	// Cached per name: a missing prop means the art pipeline has not been run on this machine, and
	// the room falls back to its primitive stand-in rather than failing to build.
	// Rooted for the same reason as the basic shapes (see Rooted above).
	static TMap<FString, UStaticMesh*> Cache;
	const FString Key(Name);
	if (UStaticMesh** Found = Cache.Find(Key))
	{
		return *Found;
	}

	const FString Path = FString::Printf(TEXT("/Game/Meshes/%s.%s"), Name, Name);
	UStaticMesh* Mesh = Rooted(LoadObject<UStaticMesh>(nullptr, *Path));
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("Prop mesh %s not found — run Tools/fetch_assets.py then Tools/build_art.py"), Name);
	}
	Cache.Add(Key, Mesh);
	return Mesh;
}

FRoomBuilder::FRoomBuilder(AActor* InOwner, USceneComponent* InParent)
	: Owner(InOwner)
	, ParentComponent(InParent)
{
}

void FRoomBuilder::AddReferencedObjects(FReferenceCollector& Collector)
{
	// Everything the builder is the sole owner of while a build pass is running. SurfaceOrigins
	// is keyed on material pointers, but every one of those keys is a value in SurfaceCache or
	// TilingCache and so is already held below — which is just as well, since rooting a key in
	// place would be rehashing a map from under itself.
	for (TPair<FString, TObjectPtr<UMaterialInstanceDynamic>>& Entry : SurfaceCache)
	{
		Collector.AddReferencedObject(Entry.Value);
	}
	for (TPair<FString, TObjectPtr<UMaterialInstanceDynamic>>& Entry : TilingCache)
	{
		Collector.AddReferencedObject(Entry.Value);
	}
	for (TPair<FString, TObjectPtr<UMaterialInstanceDynamic>>& Entry : DecalCache)
	{
		Collector.AddReferencedObject(Entry.Value);
	}
	for (TPair<UMaterialInterface*, FSurfaceOrigin>& Entry : SurfaceOrigins)
	{
		Collector.AddReferencedObject(Entry.Value.Asset);
	}
}

UMaterialInstanceDynamic* FRoomBuilder::Flat(const FLinearColor& Color, float Roughness, float Metallic) const
{
	UMaterialInterface* BaseMaterial = LoadFlatBaseMaterial();
	if (!BaseMaterial || !Owner)
	{
		return nullptr;
	}

	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(BaseMaterial, Owner);
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Color"), Color);
		Instance->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		Instance->SetScalarParameterValue(TEXT("Metallic"), Metallic);
	}
	return Instance;
}

UMaterialInstanceDynamic* FRoomBuilder::Glass(const FLinearColor& Tint, float Opacity, float Roughness) const
{
	if (!Owner)
	{
		return nullptr;
	}

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomGlass.M_RoomGlass"));
	if (!Base)
	{
		// Without the pipeline there is no translucency available, so the panes fall back to the
		// opaque stand-in. The window still reads as a window; it just cannot be seen through.
		UE_LOG(LogTemp, Warning, TEXT("M_RoomGlass not found — run Tools/build_art.py"));
		return Flat(Tint, Roughness);
	}

	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, Owner);
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
		Instance->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		Instance->SetScalarParameterValue(TEXT("RoughnessBase"), Roughness);
	}
	return Instance;
}

UMaterialInstanceDynamic* FRoomBuilder::Emissive(const FLinearColor& Tint, float Intensity) const
{
	if (!Owner)
	{
		return nullptr;
	}

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomEmissive.M_RoomEmissive"));
	if (!Base)
	{
		UE_LOG(LogTemp, Warning, TEXT("M_RoomEmissive not found — run Tools/build_art.py"));
		return Flat(Tint, 1.f);
	}

	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, Owner);
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
		Instance->SetScalarParameterValue(TEXT("Intensity"), Intensity);
	}
	return Instance;
}

UMaterialInstanceDynamic* FRoomBuilder::Print(const TCHAR* Set)
{
	const FRoomSurface PrintSet{ Set, 100.f };
	UMaterialInstanceDynamic* Instance = Surface(PrintSet, FLinearColor(0.30f, 0.29f, 0.27f));
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(1.f, 1.f, 0.f, 1.f));
		Instance->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(0.f, 0.f, 0.f, 1.f));
	}
	return Instance;
}

UMaterialInstanceDynamic* FRoomBuilder::Surface(const FRoomSurface& Set, const FLinearColor& Tint, float RoughnessScale)
{
	if (!Owner || !Set.Set)
	{
		return nullptr;
	}

	const FString Key = FString::Printf(TEXT("%s|%s|%.2f"), Set.Set, *Tint.ToString(), RoughnessScale);
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = SurfaceCache.Find(Key))
	{
		return *Found;
	}

	const FString Path = FString::Printf(TEXT("/Game/Materials/MI_%s.MI_%s"), Set.Set, Set.Set);
	UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *Path);
	if (!Parent)
	{
		// The art pipeline has not been run here. Fall back to a flat tint so the room still
		// builds and is navigable — it just looks like the old greybox.
		UE_LOG(LogTemp, Warning, TEXT("Surface MI_%s not found — run Tools/build_art.py"), Set.Set);
		return Flat(Tint * 0.2f);
	}

	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Parent, Owner);
	if (Instance)
	{
		CopyTextureParameters(Parent, Instance);
		Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
		Instance->SetScalarParameterValue(TEXT("RoughnessScale"), RoughnessScale);
		RegisterOrigin(Instance, FSurfaceOrigin{ Parent, Tint, RoughnessScale, FMath::Max(Set.TexelSizeCm, 1.f) });
	}

	SurfaceCache.Add(Key, Instance);
	return Instance;
}

namespace
{
	/**
	 * Every surface instance any builder has made, weakly keyed. Clue bodies and the curtains are
	 * built by their own FRoomBuilder from materials the dressing's builder created, and a lookup
	 * in the local map alone missed them: those parts kept one repeat per face and one crop.
	 */
	struct FSharedSurfaceOrigin
	{
		TWeakObjectPtr<UMaterialInterface> Asset;
		FLinearColor Tint;
		float RoughnessScale;
		float TexelSizeCm;
	};

	TMap<TWeakObjectPtr<UMaterialInterface>, FSharedSurfaceOrigin>& SharedSurfaceOrigins()
	{
		static TMap<TWeakObjectPtr<UMaterialInterface>, FSharedSurfaceOrigin> Registry;
		return Registry;
	}
}

void FRoomBuilder::RegisterOrigin(UMaterialInterface* Mat, const FSurfaceOrigin& Origin)
{
	SurfaceOrigins.Add(Mat, Origin);

	TMap<TWeakObjectPtr<UMaterialInterface>, FSharedSurfaceOrigin>& Registry = SharedSurfaceOrigins();
	// Instances die with the level; drop the stale entries now and then so the map stays small.
	if (Registry.Num() > 0 && Registry.Num() % 256 == 0)
	{
		for (auto It = Registry.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid() || !It.Value().Asset.IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}
	Registry.Add(Mat, FSharedSurfaceOrigin{ Origin.Asset.Get(), Origin.Tint, Origin.RoughnessScale, Origin.TexelSizeCm });
}

const FRoomBuilder::FSurfaceOrigin* FRoomBuilder::FindOrigin(UMaterialInterface* Mat)
{
	if (!Mat)
	{
		return nullptr;
	}
	if (const FSurfaceOrigin* Local = SurfaceOrigins.Find(Mat))
	{
		return Local;
	}

	const FSharedSurfaceOrigin* Shared = SharedSurfaceOrigins().Find(Mat);
	UMaterialInterface* Asset = Shared ? Shared->Asset.Get() : nullptr;
	if (!Asset)
	{
		return nullptr;
	}
	// Adopted into this builder, whose AddReferencedObjects then keeps the asset alive.
	return &SurfaceOrigins.Add(Mat, FSurfaceOrigin{ Asset, Shared->Tint, Shared->RoughnessScale, Shared->TexelSizeCm });
}

UMaterialInterface* FRoomBuilder::ResolveTiling(UMaterialInterface* Mat, const FVector& SizeUU, const FVector& Location)
{
	const FSurfaceOrigin* Origin = FindOrigin(Mat);
	if (!Origin || !Origin->Asset)
	{
		return Mat; // a flat colour, or a material no builder made — nothing to tile
	}

	float SizeU = 0.f;
	float SizeV = 0.f;
	LargestTwoAxes(SizeUU, SizeU, SizeV);

	// Rounded so parts of near-identical size share one instance. Without this the floor alone
	// would create sixty material instances, one per board.
	float TilingU = FMath::Max(FMath::RoundToFloat(SizeU / Origin->TexelSizeCm * 4.f) / 4.f, 0.05f);
	float TilingV = FMath::Max(FMath::RoundToFloat(SizeV / Origin->TexelSizeCm * 4.f) / 4.f, 0.05f);

	// Below one repeat, the part is scaled up until it gets one.
	//
	// Life-size texel density is the honest figure and for anything hand-sized it produces a flat
	// colour: a ten-centimetre chunk of plaster off a texture shot at a metre samples a tenth of
	// the photograph, and a tenth of a photograph of a wall is one smooth patch with no feature in
	// it larger than a freckle. That is the whole reason the rubble on the floor and the pieces at
	// the foot of the walls read as untextured rectangles — they were never untextured, they were
	// each wearing one plain crop of a surface that is only interesting at wall scale.
	//
	// Giving a small part a whole repeat makes its grain finer than life. At this size that is the
	// right trade every time: nobody can tell that the crazing on a piece of debris is at half
	// scale, and everybody can tell that it has none.
	const float Largest = FMath::Max(TilingU, TilingV);
	if (Largest < 1.f)
	{
		// Both axes by the same factor, so a long thin part stays long and thin.
		const float Boost = 1.f / Largest;
		TilingU *= Boost;
		TilingV *= Boost;
	}

	// Which crop of the photograph this part gets. Every basic-shape face maps 0..1, so without an
	// offset a part smaller than one repeat of the texture samples the same corner of it as every
	// other part that size — the reason a wall of torn wallpaper came out as rows of identical
	// flat rectangles. Sixteen crops is enough to break the repetition and few enough to keep the
	// material instance count bounded; the part's own position picks one, so the room is stable
	// between runs and a part never changes crop when something near it moves.
	const uint32 CropCount = 4;
	const uint32 CropSeed = GetTypeHash(FIntVector(
		FMath::FloorToInt(Location.X / 17.f),
		FMath::FloorToInt(Location.Y / 17.f),
		FMath::FloorToInt(Location.Z / 17.f)));
	const float OffsetU = (CropSeed % CropCount) / static_cast<float>(CropCount);
	const float OffsetV = ((CropSeed / CropCount) % CropCount) / static_cast<float>(CropCount);

	const FString Key = FString::Printf(TEXT("%p|%.2f|%.2f|%.2f|%.2f"), Mat, TilingU, TilingV, OffsetU, OffsetV);
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = TilingCache.Find(Key))
	{
		return *Found;
	}

	// Built from the original asset, not from Mat: a dynamic instance cannot parent another
	// dynamic instance, so the tint and roughness are re-applied here rather than inherited.
	UMaterialInstanceDynamic* Tiled = UMaterialInstanceDynamic::Create(Origin->Asset, Owner);
	if (!Tiled)
	{
		return Mat;
	}

	CopyTextureParameters(Origin->Asset, Tiled);
	Tiled->SetVectorParameterValue(TEXT("Tint"), Origin->Tint);
	Tiled->SetScalarParameterValue(TEXT("RoughnessScale"), Origin->RoughnessScale);
	Tiled->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(TilingU, TilingV, 0.f, 1.f));
	Tiled->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(OffsetU, OffsetV, 0.f, 1.f));
	// Copied first: Origin points into SurfaceOrigins, and registering Tiled adds to that same map,
	// so a rehash would have it read the value out of memory the map has just freed.
	const FSurfaceOrigin OriginCopy = *Origin;
	RegisterOrigin(Tiled, OriginCopy);
	TilingCache.Add(Key, Tiled);
	return Tiled;
}

UMaterialInstanceDynamic* FRoomBuilder::Cobweb(const FLinearColor& Tint, float Opacity, float Sharpness)
{
	if (!Owner)
	{
		return nullptr;
	}

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomWeb.M_RoomWeb"));
	if (!Base)
	{
		UE_LOG(LogTemp, Warning, TEXT("M_RoomWeb not found — run Tools/build_art.py"));
		return Flat(Tint * 0.3f, 1.f);
	}

	const FString Key = FString::Printf(TEXT("web|%s|%.2f|%.2f"), *Tint.ToString(), Opacity, Sharpness);
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = DecalCache.Find(Key))
	{
		return *Found;
	}

	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, Owner);
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
		Instance->SetScalarParameterValue(TEXT("Opacity"), RoomRestore::IsActive() ? 0.f : Opacity);
		Instance->SetScalarParameterValue(TEXT("Sharpness"), Sharpness);
		DecalCache.Add(Key, Instance);
	}
	return Instance;
}

UDecalComponent* FRoomBuilder::AddDecal(UMaterialInterface* Mat, const FVector& Location, const FRotator& Rotation, const FVector2D& SizeUU)
{
	if (!Owner || !ParentComponent || !Mat)
	{
		return nullptr;
	}

	UDecalComponent* Component = NewObject<UDecalComponent>(Owner, MakeUniqueObjectName(Owner, UDecalComponent::StaticClass(), TEXT("Stain")));
	Component->SetDecalMaterial(Mat);
	Component->SetMobility(EComponentMobility::Movable);
	Component->AttachToComponent(ParentComponent, FAttachmentTransformRules::KeepRelativeTransform);
	Component->SetRelativeLocationAndRotation(Location, Rotation);

	// DecalSize is a half-extent box: X is how far the projection reaches along the aim direction,
	// Y and Z are the patch on the surface. The reach is deliberately short — a couple of
	// centimetres past the wall — so a stain on the wall does not also appear on the back of the
	// wardrobe standing in front of it.
	Component->DecalSize = FVector(9.f, SizeUU.X * 0.5f, SizeUU.Y * 0.5f);

	// The engine hides small decals at distance to save fill rate. Half this room's damage is
	// small and the room is only four metres across, so the saving is nothing and the cost is
	// stains that pop into existence as the player walks towards the wall.
	Component->SetFadeScreenSize(0.f);

	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);
	return Component;
}

UDecalComponent* FRoomBuilder::Stain(const FRoomSurface& Set, const FVector& Location, const FRotator& Rotation,
	const FVector2D& SizeUU, const FLinearColor& Tint, float Opacity, float EdgeNoise, float RoughnessScale)
{
	if (!Owner || !Set.Set || RoomRestore::IsActive())
	{
		return nullptr;
	}

	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomDecal.M_RoomDecal"));
	UMaterialInterface* Source = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/MI_%s.MI_%s"), Set.Set, Set.Set));
	if (!Master || !Source)
	{
		// No decal master means the art pipeline has not been run here. Better a wall with no
		// damage on it than a wall with a magenta rectangle on it.
		UE_LOG(LogTemp, Warning, TEXT("M_RoomDecal or MI_%s not found — run Tools/build_art.py"), Set.Set);
		return nullptr;
	}

	// The same texel-density and crop reasoning as ResolveTiling: a stain is a window onto the
	// photograph, and without this every stain in the room would be a window onto the same corner
	// of it at the same magnification.
	const float TexelSize = FMath::Max(Set.TexelSizeCm, 1.f);
	float TilingU = FMath::Max(FMath::RoundToFloat(SizeUU.X / TexelSize * 4.f) / 4.f, 0.05f);
	float TilingV = FMath::Max(FMath::RoundToFloat(SizeUU.Y / TexelSize * 4.f) / 4.f, 0.05f);

	// And the same floor under it as ResolveTiling puts under a part: a hand-sized stain at life
	// size is one smooth crop of the photograph, which projects onto the wall as a soft blob of
	// tint with nothing in it. It is the torn edge and the grain that make it damage.
	const float Largest = FMath::Max(TilingU, TilingV);
	if (Largest < 1.f)
	{
		const float Boost = 1.f / Largest;
		TilingU *= Boost;
		TilingV *= Boost;
	}

	const uint32 CropCount = 4;
	const uint32 CropSeed = GetTypeHash(FIntVector(
		FMath::FloorToInt(Location.X / 13.f),
		FMath::FloorToInt(Location.Y / 13.f),
		FMath::FloorToInt(Location.Z / 13.f)));
	const float OffsetU = (CropSeed % CropCount) / static_cast<float>(CropCount);
	const float OffsetV = ((CropSeed / CropCount) % CropCount) / static_cast<float>(CropCount);

	const FString Key = FString::Printf(TEXT("%s|%s|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f"),
		Set.Set, *Tint.ToString(), Opacity, EdgeNoise, RoughnessScale, TilingU, TilingV, OffsetU, OffsetV);

	UMaterialInstanceDynamic* Instance = nullptr;
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = DecalCache.Find(Key))
	{
		Instance = *Found;
	}
	else
	{
		Instance = UMaterialInstanceDynamic::Create(Master, Owner);
		if (!Instance)
		{
			return nullptr;
		}

		// The maps come off the surface instance the room already uses, so a damp patch is the
		// same photographed wall as the wall it sits on, only darker and torn to shape.
		static const TCHAR* TextureParameters[] = { TEXT("BaseColorMap"), TEXT("NormalMap"), TEXT("ARMMap") };
		for (const TCHAR* ParameterName : TextureParameters)
		{
			UTexture* Texture = nullptr;
			if (Source->GetTextureParameterValue(FMaterialParameterInfo(ParameterName), Texture) && Texture)
			{
				Instance->SetTextureParameterValue(ParameterName, Texture);
			}
		}

		Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
		Instance->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(TilingU, TilingV, 0.f, 1.f));
		Instance->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(OffsetU, OffsetV, 0.f, 1.f));
		Instance->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		Instance->SetScalarParameterValue(TEXT("EdgeNoise"), EdgeNoise);
		Instance->SetScalarParameterValue(TEXT("RoughnessScale"), RoughnessScale);
		DecalCache.Add(Key, Instance);
	}

	return AddDecal(Instance, Location, Rotation, SizeUU);
}

UDecalComponent* FRoomBuilder::Crack(const FVector& Location, const FRotator& Rotation, const FVector2D& SizeUU,
	float Opacity, float Sharpness)
{
	if (!Owner || RoomRestore::IsActive())
	{
		return nullptr;
	}

	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomCrack.M_RoomCrack"));
	if (!Master)
	{
		UE_LOG(LogTemp, Warning, TEXT("M_RoomCrack not found — run Tools/build_art.py"));
		return nullptr;
	}

	const FString Key = FString::Printf(TEXT("crack|%.2f|%.2f"), Opacity, Sharpness);
	UMaterialInstanceDynamic* Instance = nullptr;
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = DecalCache.Find(Key))
	{
		Instance = *Found;
	}
	else
	{
		Instance = UMaterialInstanceDynamic::Create(Master, Owner);
		if (!Instance)
		{
			return nullptr;
		}
		Instance->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		Instance->SetScalarParameterValue(TEXT("Sharpness"), Sharpness);
		DecalCache.Add(Key, Instance);
	}

	return AddDecal(Instance, Location, Rotation, SizeUU);
}

UMaterialInstanceDynamic* FRoomBuilder::GlassCrack(const FLinearColor& Tint, float Opacity,
	float Haze, float Roughness)
{
	if (!Owner)
	{
		return nullptr;
	}

	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomGlassCrack.M_RoomGlassCrack"));
	if (!Base)
	{
		UE_LOG(LogTemp, Warning, TEXT("M_RoomGlassCrack not found — run Tools/build_art.py -ArtStage=glasscrack"));
		return nullptr;
	}

	const FString Key = FString::Printf(TEXT("glasscrack|%s|%.3f|%.3f|%.3f"), *Tint.ToString(), Opacity, Haze, Roughness);
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = DecalCache.Find(Key))
	{
		return *Found;
	}

	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, Owner);
	if (Instance)
	{
		Instance->SetVectorParameterValue(TEXT("Tint"), Tint);
		Instance->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		Instance->SetScalarParameterValue(TEXT("Haze"), Haze);
		Instance->SetScalarParameterValue(TEXT("RoughnessBase"), Roughness);
		DecalCache.Add(Key, Instance);
	}
	return Instance;
}

UStaticMeshComponent* FRoomBuilder::Add(UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& SizeUU, UMaterialInterface* Mat, bool bBlockingCollision)
{
	if (!Owner || !ParentComponent || !Mesh)
	{
		return nullptr;
	}

	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Owner, MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), TEXT("Part")));
	Component->SetStaticMesh(Mesh);
	Component->SetMobility(EComponentMobility::Movable); // no lighting build needed; Lumen lights everything dynamically
	Component->AttachToComponent(ParentComponent, FAttachmentTransformRules::KeepRelativeTransform);
	Component->SetRelativeLocationAndRotation(Location, Rotation);
	Component->SetRelativeScale3D(SizeUU / 100.f); // every basic shape is 100uu across

	if (bBlockingCollision)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Component->SetCollisionResponseToAllChannels(ECR_Block);
	}
	else
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (Mat)
	{
		Component->SetMaterial(0, ResolveTiling(Mat, SizeUU, Location));
	}

	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);
	return Component;
}

UStaticMeshComponent* FRoomBuilder::Prop(const TCHAR* Name, const FVector& Location, const FRotator& Rotation, float DesiredHeightCm, bool bBlockingCollision)
{
	UStaticMesh* Mesh = FRoomShapes::Prop(Name);
	if (!Mesh || !Owner || !ParentComponent)
	{
		return nullptr;
	}

	float Scale = 1.f;
	if (DesiredHeightCm > 0.f)
	{
		const float NaturalHeight = Mesh->GetBoundingBox().GetSize().Z;
		if (NaturalHeight > KINDA_SMALL_NUMBER)
		{
			Scale = DesiredHeightCm / NaturalHeight;
		}
	}

	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Owner, MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), TEXT("Prop")));
	Component->SetStaticMesh(Mesh); // keeps the materials the art pipeline assigned to the asset
	Component->SetMobility(EComponentMobility::Movable);
	Component->AttachToComponent(ParentComponent, FAttachmentTransformRules::KeepRelativeTransform);
	Component->SetRelativeLocationAndRotation(Location, Rotation);
	Component->SetRelativeScale3D(FVector(Scale));

	if (bBlockingCollision)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Component->SetCollisionResponseToAllChannels(ECR_Block);
	}
	else
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);
	return Component;
}

UStaticMeshComponent* FRoomBuilder::PropSeated(const TCHAR* Name, const FVector& Seat, const FRotator& Rotation, float DesiredHeightCm, bool bBlockingCollision)
{
	UStaticMeshComponent* Component = Prop(Name, Seat, Rotation, DesiredHeightCm, bBlockingCollision);
	if (!Component || !Component->GetStaticMesh())
	{
		return Component;
	}

	// Where the prop's box actually ended up, relative to the point it was asked to stand on. The
	// box is transformed rather than measured axis by axis, so this stays correct for a prop that
	// has been rolled onto its side — which is the case that was worst.
	const FBox Local = Component->GetStaticMesh()->GetBoundingBox();
	const FTransform Placement(Rotation, FVector::ZeroVector, Component->GetRelativeScale3D());
	const FBox Placed = Local.TransformBy(Placement);

	const FVector Correction(
		(Placed.Min.X + Placed.Max.X) * 0.5f,
		(Placed.Min.Y + Placed.Max.Y) * 0.5f,
		Placed.Min.Z);

	Component->SetRelativeLocation(Seat - Correction);
	return Component;
}

UProceduralMeshComponent* FRoomBuilder::Cloth(const FVector& Centre, const FRotator& Facing, const FVector2D& SizeUU,
	float Rumple, float EdgeFall, int32 Seed, UMaterialInterface* Mat, float TexelSizeCm, bool bWorn)
{
	if (!Owner || !ParentComponent)
	{
		return nullptr;
	}

	// About two centimetres a step, which is fine enough that the ragged outline does not read as
	// a staircase, and bounded so a dust sheet over a whole room does not cost a hundred thousand
	// triangles.
	const int32 Cols = FMath::Clamp(FMath::RoundToInt(SizeUU.X / 2.2f), 12, 96);
	const int32 Rows = FMath::Clamp(FMath::RoundToInt(SizeUU.Y / 2.2f), 12, 96);
	const float Thickness = 0.7f;
	const float EdgeWidth = FMath::Max(SizeUU.GetMin() * 0.16f, 10.f);

	FRandomStream Weave(Seed);
	const float Grain = Weave.FRandRange(0.f, 40.f);

	// Where the cloth has rotted away: the outline is pulled in by a wandering amount and two
	// holes are eaten out of the middle.
	struct FHole { float U; float V; float RU; float RV; };
	FHole Holes[2];
	for (FHole& Hole : Holes)
	{
		Hole.U = Weave.FRandRange(0.2f, 0.8f);
		Hole.V = Weave.FRandRange(0.2f, 0.8f);
		// Small. At a tenth of the piece a hole plus the frayed hem meet each other and take a
		// whole corner off, and what is left reads as a torn flag rather than as worn cloth.
		Hole.RU = Weave.FRandRange(0.028f, 0.06f);
		Hole.RV = Weave.FRandRange(0.028f, 0.06f);
	}

	auto Solid = [&](float U, float V) -> bool
	{
		if (!bWorn)
		{
			return true;
		}
		// The hem, eaten in by up to a twelfth of the piece and never by the same amount twice.
		const float Frayed = 0.038f * (0.5f + 0.5f * FMath::PerlinNoise1D((U + V * 1.7f) * 5.3f + Grain));
		if (U < Frayed || U > 1.f - Frayed || V < Frayed || V > 1.f - Frayed)
		{
			return false;
		}
		for (const FHole& Hole : Holes)
		{
			const float DU = (U - Hole.U) / Hole.RU;
			const float DV = (V - Hole.V) / Hole.RV;
			const float Edge = 1.f + 0.5f * FMath::PerlinNoise2D(FVector2D(U * 13.f + Grain, V * 13.f));
			if (DU * DU + DV * DV < Edge * Edge)
			{
				return false;
			}
		}
		return true;
	};

	auto Surface = [&](float U, float V) -> FVector
	{
		const float X = (U - 0.5f) * SizeUU.X;
		const float Y = (V - 0.5f) * SizeUU.Y;

		// Two octaves of sag. One alone gives an even swell that reads as a moulded lid.
		float Height = Rumple * 0.62f * FMath::PerlinNoise2D(FVector2D(U * 3.1f + Grain, V * 4.7f));
		Height += Rumple * 0.38f * FMath::PerlinNoise2D(FVector2D(U * 8.3f + Grain, V * 11.9f));

		// And the fall over the edges of whatever it is lying on. Cloth does not stop at the edge
		// of a mattress, it goes over it, and that fall is most of what says the thing underneath
		// has a shape at all.
		const float ToEdge = FMath::Min(
			FMath::Min(U, 1.f - U) * SizeUU.X,
			FMath::Min(V, 1.f - V) * SizeUU.Y);
		const float Over = FMath::Clamp(1.f - ToEdge / EdgeWidth, 0.f, 1.f);
		Height -= EdgeFall * FMath::Pow(Over, 1.7f);

		return FVector(X, Y, Height);
	};

	const int32 Grid = Cols * Rows;
	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Tris;
	Verts.SetNum(Grid * 2);
	Normals.Init(FVector::ZeroVector, Grid * 2);
	UVs.SetNum(Grid * 2);
	Tangents.SetNum(Grid * 2);

	for (int32 Col = 0; Col < Cols; ++Col)
	{
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			const float U = Col / static_cast<float>(Cols - 1);
			const float V = Row / static_cast<float>(Rows - 1);
			const FVector Point = Surface(U, V);
			const int32 Index = Col * Rows + Row;
			Verts[Index] = Point;
			Verts[Index + Grid] = Point - FVector(0.f, 0.f, Thickness);
			const FVector2D UV(Point.X / TexelSizeCm, Point.Y / TexelSizeCm);
			UVs[Index] = UV;
			UVs[Index + Grid] = UV;
		}
	}

	// Both windings per face, and the shading normal forced by which sheet the triangle is in.
	// The curtains learned this the hard way: winding decides what the rasteriser keeps and the
	// normal array decides how it is lit, and a single-sided material makes the first of them a
	// silent killer.
	auto Face = [&](int32 A, int32 B, int32 C, bool bUpward)
	{
		Tris.Add(A);
		Tris.Add(B);
		Tris.Add(C);
		Tris.Add(A);
		Tris.Add(C);
		Tris.Add(B);

		FVector N = FVector::CrossProduct(Verts[B] - Verts[A], Verts[C] - Verts[A]);
		if ((N.Z > 0.f) != bUpward)
		{
			N = -N;
		}
		Normals[A] += N;
		Normals[B] += N;
		Normals[C] += N;
	};

	for (int32 Col = 0; Col + 1 < Cols; ++Col)
	{
		for (int32 Row = 0; Row + 1 < Rows; ++Row)
		{
			const float U0 = Col / static_cast<float>(Cols - 1);
			const float U1 = (Col + 1) / static_cast<float>(Cols - 1);
			const float V0 = Row / static_cast<float>(Rows - 1);
			const float V1 = (Row + 1) / static_cast<float>(Rows - 1);
			if (!Solid(U0, V0) || !Solid(U1, V0) || !Solid(U0, V1) || !Solid(U1, V1))
			{
				continue;
			}

			const int32 A = Col * Rows + Row;
			const int32 B = (Col + 1) * Rows + Row;
			const int32 C = (Col + 1) * Rows + Row + 1;
			const int32 D = Col * Rows + Row + 1;

			Face(A, B, C, /*bUpward*/ true);
			Face(A, C, D, /*bUpward*/ true);
			Face(A + Grid, B + Grid, C + Grid, /*bUpward*/ false);
			Face(A + Grid, C + Grid, D + Grid, /*bUpward*/ false);
		}
	}

	for (int32 Col = 0; Col < Cols; ++Col)
	{
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			const int32 Index = Col * Rows + Row;
			const int32 Before = FMath::Max(Col - 1, 0) * Rows + Row;
			const int32 After = FMath::Min(Col + 1, Cols - 1) * Rows + Row;
			const FVector Along = (Verts[After] - Verts[Before]).GetSafeNormal();
			Tangents[Index] = FProcMeshTangent(Along, false);
			Tangents[Index + Grid] = FProcMeshTangent(Along, false);

			Normals[Index] = Normals[Index].GetSafeNormal();
			Normals[Index + Grid] = Normals[Index + Grid].GetSafeNormal();
		}
	}

	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Owner, MakeUniqueObjectName(Owner, UProceduralMeshComponent::StaticClass(), TEXT("Cloth")));
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->AttachToComponent(ParentComponent, FAttachmentTransformRules::KeepRelativeTransform);
	Mesh->SetRelativeLocationAndRotation(Centre, Facing);
	Mesh->bUseAsyncCooking = false;
	Mesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, TArray<FLinearColor>(), Tangents, /*bCreateCollision*/ false);
	if (Mat)
	{
		// The UVs are already in repeats, so the instance must not scale them again.
		if (UMaterialInstanceDynamic* Instance = Cast<UMaterialInstanceDynamic>(Mat))
		{
			Instance->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(1.f, 1.f, 0.f, 1.f));
			Instance->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(0.f, 0.f, 0.f, 1.f));
		}
		Mesh->SetMaterial(0, Mat);
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();
	Owner->AddInstanceComponent(Mesh);
	return Mesh;
}

UProceduralMeshComponent* FRoomBuilder::Pane(const FVector& Centre, const FRotator& Facing, const FVector2D& SizeUU,
	const FPaneDamage& Damage, int32 Seed, UMaterialInterface* Mat, UMaterialInterface* SplitMat)
{
	if (!Owner || !ParentComponent)
	{
		return nullptr;
	}

	// Four and a half millimetres a step, and a crack is one cell wide.
	//
	// A crack cut by testing the four corners of every cell comes out *dashed*: a split three
	// millimetres across only removes a cell when it happens to pass within a millimetre and a
	// half of one of its corners, and on a six-millimetre grid that is a miss more often than not.
	// The fix is not a finer grid, it is a different question — a cell goes if the split crosses
	// the cell *at all*, which makes the crack exactly one cell wide and therefore continuous by
	// construction, and the grid step is then what sets how fine a crack can be.
	// ...but only where there is damage to resolve. An undamaged pane is a flat rectangle, and
	// a flat rectangle needs four vertices, not nine thousand. Fourteen of this window's sixteen
	// panes are whole, and at the crack grid each of them was costing seventeen thousand
	// triangles to describe a sheet of glass that two triangles describe exactly.
	const bool bWhole = Damage.HoleRadiusCm <= 0.f && Damage.StarRays == 0 && Damage.EdgeCracks == 0;

	const int32 Cols = bWhole ? 2 : FMath::Clamp(FMath::RoundToInt(SizeUU.X / 0.45f), 16, 140);
	const int32 Rows = bWhole ? 2 : FMath::Clamp(FMath::RoundToInt(SizeUU.Y / 0.45f), 16, 140);
	const float CellDiagonal = FVector2D(SizeUU.X / Cols, SizeUU.Y / Rows).Size();

	FRandomStream Break(Seed);
	const float Grain = Break.FRandRange(0.f, 30.f);
	const FVector2D BreakCm((Damage.BreakAt.X - 0.5f) * SizeUU.X, (Damage.BreakAt.Y - 0.5f) * SizeUU.Y);
	const FVector2D HalfSize = SizeUU * 0.5f;

	// A crack is a *gap* in the glass rather than a line drawn on it, which is the whole reason
	// this moved into the mesh. Drawn as bars it was a heap of sticks lying on the pane — bars
	// have to be thick enough to render, and anything thick enough to render shows its side. A
	// missing three millimetres shows nothing but the two edges either side of it, which is what
	// a split in glass is.
	struct FSplit { FVector2D From; FVector2D To; float Half; };
	TArray<FSplit> Splits;
	Splits.Reserve(64);

	// One crack, wandering. It kinks as it goes because it follows whatever is weakest in front of
	// it, and it narrows because it is running out of the energy that drove it.
	auto Wander = [&](FVector2D At, float Bearing, float Length, float Half, int32 Legs)
	{
		for (int32 Leg = 0; Leg < Legs; ++Leg)
		{
			const float Step = Length / Legs;
			const float Radians = FMath::DegreesToRadians(Bearing);
			FVector2D To = At + FVector2D(FMath::Cos(Radians), FMath::Sin(Radians)) * Step;
			To.X = FMath::Clamp(To.X, -HalfSize.X, HalfSize.X);
			To.Y = FMath::Clamp(To.Y, -HalfSize.Y, HalfSize.Y);

			const float Taper = Half * FMath::Lerp(1.f, 0.42f, Leg / static_cast<float>(FMath::Max(Legs, 1)));
			Splits.Add({ At, To, Taper });

			// A fork now and then: one side of a split takes over and the other stops.
			if (Break.FRand() < 0.3f && Splits.Num() < 56)
			{
				const float ForkRadians = FMath::DegreesToRadians(Bearing + Break.FRandRange(-58.f, 58.f));
				FVector2D Fork = To + FVector2D(FMath::Cos(ForkRadians), FMath::Sin(ForkRadians)) * Step * Break.FRandRange(0.35f, 0.8f);
				Fork.X = FMath::Clamp(Fork.X, -HalfSize.X, HalfSize.X);
				Fork.Y = FMath::Clamp(Fork.Y, -HalfSize.Y, HalfSize.Y);
				Splits.Add({ To, Fork, Taper * 0.7f });
			}

			At = To;
			Bearing += Break.FRandRange(-19.f, 19.f);
		}
	};

	// The star, if it was hit: splits running out from the point of impact.
	const float Span = FMath::Min(SizeUU.X, SizeUU.Y);
	for (int32 Ray = 0; Ray < Damage.StarRays; ++Ray)
	{
		const float Bearing = Ray * (360.f / FMath::Max(Damage.StarRays, 1)) + Break.FRandRange(-15.f, 15.f);
		Wander(BreakCm, Bearing, Span * Break.FRandRange(0.3f, 0.85f), 0.06f, 3);
	}

	// And the splits a house puts in glass on its own: in from an edge, where the pane is held and
	// the frame has been moving for fifty years. These start at the rebate because that is where
	// the load is, which is also why they are the cracks that turn up in windows nobody touched.
	for (int32 Crack = 0; Crack < Damage.EdgeCracks; ++Crack)
	{
		const int32 Side = Break.RandRange(0, 3);
		const float Along = Break.FRandRange(-0.42f, 0.42f);
		FVector2D At;
		float Bearing = 0.f;
		switch (Side)
		{
		case 0: At = FVector2D(-HalfSize.X, Along * SizeUU.Y); Bearing = 0.f; break;
		case 1: At = FVector2D(HalfSize.X, Along * SizeUU.Y); Bearing = 180.f; break;
		case 2: At = FVector2D(Along * SizeUU.X, -HalfSize.Y); Bearing = 90.f; break;
		default: At = FVector2D(Along * SizeUU.X, HalfSize.Y); Bearing = -90.f; break;
		}
		Wander(At, Bearing + Break.FRandRange(-42.f, 42.f), Span * Break.FRandRange(0.35f, 1.1f), 0.05f, 3);
	}

	// Three wedges taken out around the hole, so its outline has corners: a piece leaves a pane
	// along the cracks that freed it, and a hole with no corners is a drilled one.
	struct FSlit { float Bearing; float Spread; float Reach; };
	FSlit Slits[3];
	for (FSlit& Slit : Slits)
	{
		Slit.Bearing = Break.FRandRange(0.f, 2.f * PI);
		Slit.Spread = Break.FRandRange(0.1f, 0.34f);
		Slit.Reach = Break.FRandRange(1.35f, 2.3f);
	}

	auto Solid = [&](float U, float V) -> bool
	{
		const FVector2D At((U - 0.5f) * SizeUU.X, (V - 0.5f) * SizeUU.Y);

		if (Damage.HoleRadiusCm > 0.f)
		{
			const FVector2D Offset = At - BreakCm;
			const float Distance = Offset.Size();
			if (Distance < KINDA_SMALL_NUMBER)
			{
				return false;
			}
			const float Bearing = FMath::Atan2(Offset.Y, Offset.X);

			// The edge of the hole as a radius that wanders with the angle. Sampled on a circle so
			// it joins up at the far side instead of seaming where the angle wraps.
			float Edge = Damage.HoleRadiusCm * (0.66f + 0.5f * FMath::Abs(FMath::PerlinNoise2D(
				FVector2D(FMath::Cos(Bearing) * 2.3f + Grain, FMath::Sin(Bearing) * 2.3f))));

			for (const FSlit& Slit : Slits)
			{
				const float Off = FMath::Abs(FMath::UnwindRadians(Bearing - Slit.Bearing));
				if (Off < Slit.Spread)
				{
					const float Along = 1.f - Off / Slit.Spread;
					Edge = FMath::Max(Edge, Damage.HoleRadiusCm * FMath::Lerp(1.f, Slit.Reach, Along * Along));
				}
			}

			if (Distance < Edge)
			{
				return false;
			}
		}

		return true;
	};

	// The splits are tested against the middle of a cell rather than its corners, with the cell's
	// own half-diagonal added to the width, so a cell goes whenever a split crosses it.
	auto Fractured = [&](float U, float V) -> bool
	{
		if (SplitMat)
		{
			return false; // drawn, not cut
		}
		const FVector2D At((U - 0.5f) * SizeUU.X, (V - 0.5f) * SizeUU.Y);
		for (const FSplit& Fracture : Splits)
		{
			const FVector2D Run = Fracture.To - Fracture.From;
			const float LengthSq = Run.SizeSquared();
			const float Along = LengthSq > KINDA_SMALL_NUMBER
				? FMath::Clamp(FVector2D::DotProduct(At - Fracture.From, Run) / LengthSq, 0.f, 1.f)
				: 0.f;
			if (FVector2D::Distance(At, Fracture.From + Run * Along) < Fracture.Half + CellDiagonal * 0.5f)
			{
				return true;
			}
		}
		return false;
	};

	const int32 Grid = Cols * Rows;
	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Tris;
	Verts.SetNum(Grid);
	Normals.Init(FVector::ZeroVector, Grid);
	UVs.SetNum(Grid);
	Tangents.SetNum(Grid);

	for (int32 Col = 0; Col < Cols; ++Col)
	{
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			const float U = Col / static_cast<float>(Cols - 1);
			const float V = Row / static_cast<float>(Rows - 1);
			const int32 Index = Col * Rows + Row;
			Verts[Index] = FVector((U - 0.5f) * SizeUU.X, (V - 0.5f) * SizeUU.Y, 0.f);
			UVs[Index] = FVector2D(U, V);
		}
	}

	// CRITICAL: wound so the face the player is looking at is the *front* face, and on a
	// translucent material that is not a culling question, it is the whole appearance.
	//
	// M_RoomGlass sets its opacity to Lerp(Opacity, 1.0, Fresnel), which is what makes a pane
	// nearly clear head-on and a pale sheet at a grazing angle — exactly what real glass does. The
	// Fresnel node reads the *shading* normal, and for a two-sided material the renderer flips
	// that normal according to the triangle's winding, not according to the normal array. Wind the
	// sheet the wrong way and every pixel of it is treated as the back of the surface: the normal
	// points away from the camera, the Fresnel term goes to one, the opacity goes to one, and a
	// translucent pane renders as an opaque rectangle of its own near-black tint.
	//
	// Which is precisely what a smashed pane looked like — a black rectangle with the hole showing
	// through it as the only bright thing in it. The curtains and the bedding never hit this
	// because they emit both windings, so one of the two is always right.
	auto Face = [&](int32 A, int32 B, int32 C)
	{
		Tris.Add(A);
		Tris.Add(C);
		Tris.Add(B);

		FVector N = FVector::CrossProduct(Verts[B] - Verts[A], Verts[C] - Verts[A]);
		if (N.Z < 0.f)
		{
			N = -N;
		}
		Normals[A] += N;
		Normals[B] += N;
		Normals[C] += N;
	};

	for (int32 Col = 0; Col + 1 < Cols; ++Col)
	{
		for (int32 Row = 0; Row + 1 < Rows; ++Row)
		{
			const float U0 = Col / static_cast<float>(Cols - 1);
			const float U1 = (Col + 1) / static_cast<float>(Cols - 1);
			const float V0 = Row / static_cast<float>(Rows - 1);
			const float V1 = (Row + 1) / static_cast<float>(Rows - 1);
			if (!Solid(U0, V0) || !Solid(U1, V0) || !Solid(U0, V1) || !Solid(U1, V1))
			{
				continue;
			}
			if (Fractured((U0 + U1) * 0.5f, (V0 + V1) * 0.5f))
			{
				continue;
			}

			const int32 A = Col * Rows + Row;
			const int32 B = (Col + 1) * Rows + Row;
			const int32 C = (Col + 1) * Rows + Row + 1;
			const int32 D = Col * Rows + Row + 1;

			Face(A, B, C);
			Face(A, C, D);
		}
	}

	for (int32 Index = 0; Index < Grid; ++Index)
	{
		Tangents[Index] = FProcMeshTangent(FVector(1.f, 0.f, 0.f), false);
		Normals[Index] = Normals[Index].GetSafeNormal();
	}

	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Owner, MakeUniqueObjectName(Owner, UProceduralMeshComponent::StaticClass(), TEXT("Pane")));
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->AttachToComponent(ParentComponent, FAttachmentTransformRules::KeepRelativeTransform);
	Mesh->SetRelativeLocationAndRotation(Centre, Facing);
	Mesh->bUseAsyncCooking = false;
	Mesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, TArray<FLinearColor>(), Tangents, /*bCreateCollision*/ false);
	if (Mat)
	{
		Mesh->SetMaterial(0, Mat);
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// What should print on the far wall is the muntin grid, not a dim rectangle over it.
	Mesh->SetCastShadow(false);
	Mesh->RegisterComponent();
	Owner->AddInstanceComponent(Mesh);

	// Drawn splits: one bar per leg of the network, standing a few millimetres proud of the glass
	// so that it takes a highlight. Where a bar is put and which way it points come out of the
	// same two numbers — the span itself — which is the one rule this room keeps relearning.
	if (SplitMat)
	{
		for (const FSplit& Fracture : Splits)
		{
			const FVector2D Leg = Fracture.To - Fracture.From;
			const float Length = Leg.Size();
			if (Length < 0.6f)
			{
				continue;
			}
			const FVector2D Middle = Fracture.From + Leg * 0.5f;
			const FVector Along = Facing.RotateVector(FVector(Leg.X, Leg.Y, 0.f)).GetSafeNormal();
			const FVector At = Centre + Facing.RotateVector(FVector(Middle.X, Middle.Y, 0.45f));
			Add(FRoomShapes::Cube(), At, FRotationMatrix::MakeFromZ(Along).Rotator(),
				FVector(0.42f, 0.55f, Length + 0.3f), SplitMat, /*bBlockingCollision*/ false);
		}
	}

	return Mesh;
}

UProceduralMeshComponent* FRoomBuilder::Lathe(const FVector& Base, const FRotator& Rotation, const TArray<FVector2D>& Profile,
	int32 Segments, UMaterialInterface* Mat, float TexelSizeCm)
{
	if (!Owner || !ParentComponent || Profile.Num() < 2)
	{
		return nullptr;
	}
	Segments = FMath::Max(Segments, 6);
	const int32 Points = Profile.Num();
	const int32 Ring = Segments + 1; // the seam is doubled so the UVs can close
	TexelSizeCm = FMath::Max(TexelSizeCm, 1.f);

	// The normal of each segment in the profile's own (radius, height) plane. Walking out, up, over
	// and down, the solid is always on the same side of the walk, so (dZ, -dR) points off the
	// surface: out of the wall on the outside, up off the rim, and in towards the axis inside.
	TArray<FVector2D> SegmentNormals;
	SegmentNormals.SetNum(Points - 1);
	for (int32 i = 0; i + 1 < Points; ++i)
	{
		const FVector2D Step = Profile[i + 1] - Profile[i];
		SegmentNormals[i] = Step.SizeSquared() < KINDA_SMALL_NUMBER ? FVector2D::ZeroVector : FVector2D(Step.Y, -Step.X).GetSafeNormal();
	}
	TArray<FVector2D> PointNormals;
	TArray<float> PathLength;
	PointNormals.SetNum(Points);
	PathLength.SetNum(Points);
	float MaxRadius = 1.f;
	for (int32 i = 0; i < Points; ++i)
	{
		// A repeated point sits between a real segment and an empty one, so it takes the normal of
		// the real one alone: that is what makes a repeat a hard edge.
		const FVector2D Sum = (i > 0 ? SegmentNormals[i - 1] : FVector2D::ZeroVector) + (i + 1 < Points ? SegmentNormals[i] : FVector2D::ZeroVector);
		PointNormals[i] = Sum.GetSafeNormal();
		PathLength[i] = i > 0 ? PathLength[i - 1] + FVector2D::Distance(Profile[i], Profile[i - 1]) : 0.f;
		MaxRadius = FMath::Max(MaxRadius, Profile[i].X);
	}
	const float RepeatsAround = FMath::Max(1.f, FMath::RoundToFloat(2.f * PI * MaxRadius / TexelSizeCm));

	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Tris;
	Verts.Reserve(Points * Ring);
	for (int32 i = 0; i < Points; ++i)
	{
		for (int32 s = 0; s < Ring; ++s)
		{
			const float A = 2.f * PI * s / Segments;
			const float C = FMath::Cos(A);
			const float S = FMath::Sin(A);
			Verts.Add(FVector(Profile[i].X * C, Profile[i].X * S, Profile[i].Y));
			Normals.Add(FVector(PointNormals[i].X * C, PointNormals[i].X * S, PointNormals[i].Y));
			UVs.Add(FVector2D(RepeatsAround * s / Segments, PathLength[i] / TexelSizeCm));
			Tangents.Add(FProcMeshTangent(FVector(-S, C, 0.f), false));
		}
	}
	for (int32 i = 0; i + 1 < Points; ++i)
	{
		if (SegmentNormals[i].IsZero())
		{
			continue;
		}
		for (int32 s = 0; s < Segments; ++s)
		{
			const int32 A = i * Ring + s;
			const int32 B = i * Ring + s + 1;
			const int32 C = (i + 1) * Ring + s + 1;
			const int32 D = (i + 1) * Ring + s;
			// Both windings: the rasteriser keeps whichever faces the eye, and the normal array
			// already says which way the surface faces (the curtains' lesson).
			for (const int32 Index : { A, B, C, A, C, D, A, C, B, A, D, C })
			{
				Tris.Add(Index);
			}
		}
	}

	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Owner, MakeUniqueObjectName(Owner, UProceduralMeshComponent::StaticClass(), TEXT("Lathe")));
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->AttachToComponent(ParentComponent, FAttachmentTransformRules::KeepRelativeTransform);
	Mesh->SetRelativeLocationAndRotation(Base, Rotation);
	Mesh->bUseAsyncCooking = false;
	Mesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, TArray<FLinearColor>(), Tangents, /*bCreateCollision*/ false);
	if (Mat)
	{
		if (UMaterialInstanceDynamic* Instance = Cast<UMaterialInstanceDynamic>(Mat))
		{
			Instance->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(1.f, 1.f, 0.f, 1.f));
			Instance->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(0.f, 0.f, 0.f, 1.f));
		}
		Mesh->SetMaterial(0, Mat);
	}
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->RegisterComponent();
	Owner->AddInstanceComponent(Mesh);
	return Mesh;
}

UStaticMeshComponent* FRoomBuilder::Box(const FVector& Location, const FRotator& Rotation, const FVector& SizeUU, UMaterialInterface* Mat, bool bBlockingCollision)
{
	return Add(FRoomShapes::Cube(), Location, Rotation, SizeUU, Mat, bBlockingCollision);
}

UStaticMeshComponent* FRoomBuilder::Cyl(const FVector& Location, const FRotator& Rotation, const FVector& SizeUU, UMaterialInterface* Mat, bool bBlockingCollision)
{
	return Add(FRoomShapes::Cylinder(), Location, Rotation, SizeUU, Mat, bBlockingCollision);
}

UStaticMeshComponent* FRoomBuilder::Sph(const FVector& Location, float Diameter, UMaterialInterface* Mat, bool bBlockingCollision)
{
	return Add(FRoomShapes::Sphere(), Location, FRotator::ZeroRotator, FVector(Diameter), Mat, bBlockingCollision);
}

UStaticMeshComponent* FRoomBuilder::Mark(const FVector& Location, const FRotator& Rotation, const FVector2D& SizeUU, UMaterialInterface* Mat)
{
	// 0.4uu thick and offset along its own up axis by half that, so the slab's visible face sits
	// just proud of the wall/floor it is painted onto rather than fighting it depth-wise.
	UStaticMeshComponent* Component = Add(FRoomShapes::Cube(), Location, Rotation, FVector(SizeUU.X, SizeUU.Y, 0.4f), Mat, /*bBlockingCollision*/ false);
	if (Component)
	{
		Component->AddLocalOffset(FVector(0.f, 0.f, 0.6f));
	}
	return Component;
}

void FRoomBuilder::Sconce(const FVector& WallPoint, float Yaw, float CandleLength, UMaterialInterface* Brass, UMaterialInterface* Wax, UMaterialInterface* Wick)
{
	const FRotator Turn(0.f, Yaw, 0.f);
	auto At = [&](float Out, float Across, float Up) { return WallPoint + Turn.RotateVector(FVector(Out, Across, Up)); };

	// The backplate: a cast plate with a raised field on it and a boss where the arm comes out.
	Box(At(0.6f, 0.f, 0.f), Turn, FVector(1.2f, 9.f, 17.f), Brass, false);
	Box(At(1.5f, 0.f, 0.f), Turn, FVector(0.8f, 6.5f, 13.f), Brass, false);
	Sph(At(1.2f, 0.f, 9.2f), 3.2f, Brass);
	Sph(At(1.2f, 0.f, -9.2f), 3.2f, Brass);
	Sph(At(2.4f, 0.f, -4.f), 3.6f, Brass);

	// The arm: out of the boss horizontally, round a quarter circle, and up into the pan — swept
	// in segments with a ball at every joint, the way the ceiling hook is, so it reads as one bent
	// rod rather than a chain of sticks.
	const float Radius = 8.f;
	const FVector2D Centre(2.4f, -4.f + Radius);
	const int32 Segments = 7;
	FVector Previous = At(Centre.X, 0.f, Centre.Y - Radius);
	for (int32 i = 1; i <= Segments; ++i)
	{
		const float A = FMath::DegreesToRadians(-90.f + 90.f * i / Segments);
		const FVector Next = At(Centre.X + Radius * FMath::Cos(A), 0.f, Centre.Y + Radius * FMath::Sin(A));
		const FVector Step = Next - Previous;
		Cyl((Previous + Next) * 0.5f, FRotationMatrix::MakeFromZ(Step.GetSafeNormal()).Rotator(), FVector(1.7f, 1.7f, Step.Size() + 0.2f), Brass, false);
		Sph(Next, 1.8f, Brass);
		Previous = Next;
	}
	const float PanOut = Centre.X + Radius;
	const float PanZ = Centre.Y + 2.5f;
	Cyl(At(PanOut, 0.f, Centre.Y + 1.2f), Turn, FVector(1.7f, 1.7f, 2.6f), Brass, false);

	// Drip pan, with a rolled rim, and the socket the candle stands in.
	Cyl(At(PanOut, 0.f, PanZ), Turn, FVector(10.f, 10.f, 0.8f), Brass, false);
	Cyl(At(PanOut, 0.f, PanZ + 0.6f), Turn, FVector(10.4f, 10.4f, 0.5f), Brass, false);
	Cyl(At(PanOut, 0.f, PanZ + 1.9f), Turn, FVector(3.4f, 3.4f, 3.f), Brass, false);

	// The candle, down in its socket, the wax that ran over the rim and pooled in the pan, and the
	// wick burnt black.
	const float CandleBase = PanZ + 1.f;
	Cyl(At(PanOut, 0.f, CandleBase + CandleLength * 0.5f), Turn, FVector(2.3f, 2.3f, CandleLength), Wax, false);
	Cyl(At(PanOut + 0.6f, -0.4f, PanZ + 0.55f), Turn, FVector(6.2f, 5.4f, 0.4f), Wax, false);
	const float Runs[3][3] = { { 1.1f, 0.3f, 0.55f }, { -0.5f, 1.05f, 0.35f }, { -0.9f, -0.7f, 0.7f } };
	for (const auto& Run : Runs)
	{
		// From the lip down, ending in a bead, and never below the socket's rim.
		const float Top = CandleBase + CandleLength;
		const float Length = FMath::Min(CandleLength * Run[2], CandleLength - 2.6f);
		Box(At(PanOut + Run[0], Run[1], Top - Length * 0.5f), Turn, FVector(0.6f, 0.6f, Length), Wax, false);
		Sph(At(PanOut + Run[0], Run[1], Top - Length), 0.9f, Wax);
	}
	Cyl(At(PanOut, 0.f, CandleBase + CandleLength + 0.5f), Turn, FVector(0.3f, 0.3f, 1.1f), Wick, false);

	// The finale's house: the candle is burning.
	if (RoomRestore::IsActive())
	{
		const FVector Flame = At(PanOut, 0.f, CandleBase + CandleLength + 2.6f);
		if (UStaticMeshComponent* Tongue = Add(FRoomShapes::Sphere(), Flame, Turn, FVector(1.1f, 1.1f, 3.2f), RoomRestore::Glow(Owner, 12.f), false))
		{
			Tongue->SetCastShadow(false);
		}
		RoomRestore::Lamp(Owner, ParentComponent, Flame + FVector(0.f, 0.f, 2.f), 180.f, 700.f, /*bShadows*/ false);
	}
}

UInstancedStaticMeshComponent* FRoomBuilder::Instances(UStaticMesh* Mesh, UMaterialInterface* Mat)
{
	if (!Owner || !ParentComponent || !Mesh)
	{
		return nullptr;
	}

	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(Owner, MakeUniqueObjectName(Owner, UInstancedStaticMeshComponent::StaticClass(), TEXT("Instances")));
	Component->SetStaticMesh(Mesh);
	Component->SetMobility(EComponentMobility::Movable);
	Component->AttachToComponent(ParentComponent, FAttachmentTransformRules::KeepRelativeTransform);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Mat)
	{
		Component->SetMaterial(0, Mat);
	}
	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);
	return Component;
}
