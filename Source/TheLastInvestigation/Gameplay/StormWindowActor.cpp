#include "StormWindowActor.h"
#include "RoomBuildLibrary.h"
#include "StormForestActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"

namespace
{
	/** The rooms with windows, and everything under the house as one. */
	enum class EStormRoom : uint8 { Bedroom, Corridor, Nursery, Study, Bathroom, Hall, Living, Kitchen, Library, Music, Cellar, Unknown };

	EStormRoom StormRoomOf(const AActor* Actor)
	{
		static const TPair<const TCHAR*, EStormRoom> Names[] = {
			{ TEXT("InvestigationRoomActor"), EStormRoom::Bedroom }, { TEXT("CorridorActor"), EStormRoom::Corridor },
			{ TEXT("NurseryActor"), EStormRoom::Nursery }, { TEXT("StudyActor"), EStormRoom::Study },
			{ TEXT("BathroomActor"), EStormRoom::Bathroom }, { TEXT("GrandStaircaseActor"), EStormRoom::Hall },
			{ TEXT("LivingRoomActor"), EStormRoom::Living }, { TEXT("KitchenActor"), EStormRoom::Kitchen },
			{ TEXT("LibraryActor"), EStormRoom::Library }, { TEXT("MusicRoomActor"), EStormRoom::Music },
			{ TEXT("CellarActor"), EStormRoom::Cellar } };
		const FString Class = Actor ? Actor->GetClass()->GetName() : FString();
		for (const TPair<const TCHAR*, EStormRoom>& Name : Names)
		{
			if (Class == Name.Key)
			{
				return Name.Value;
			}
		}
		return EStormRoom::Unknown;
	}

	/** Whether light from Room's windows can be seen with the eye in From, through the doors and arches between. */
	bool StormLightReaches(EStormRoom From, EStormRoom Room, float EyeZ)
	{
		using E = EStormRoom;
		if (From == Room || From == E::Unknown || Room == E::Unknown)
		{
			return true;
		}
		switch (From)
		{
		case E::Bedroom: return Room == E::Corridor || Room == E::Nursery;
		case E::Nursery: return Room == E::Corridor || Room == E::Bedroom;
		case E::Study:
		case E::Bathroom: return Room == E::Corridor;
		case E::Corridor: return Room == E::Bedroom || Room == E::Nursery || Room == E::Study || Room == E::Hall;
		// Two storeys: the arches upstairs from the gallery and the flights, the rooms below from the
		// flights and the floor.
		case E::Hall: return EyeZ > -120.f ? (Room == E::Library || Room == E::Music || Room == E::Corridor) : (Room == E::Living || Room == E::Kitchen);
		case E::Living: return Room == E::Hall || Room == E::Kitchen;
		case E::Kitchen: return Room == E::Hall || Room == E::Living;
		case E::Library: return Room == E::Hall || Room == E::Music;
		case E::Music: return Room == E::Hall || Room == E::Library;
		case E::Cellar: return Room == E::Hall;
		default: return true;
		}
	}

	const FLinearColor LightningColor(0.72f, 0.82f, 1.f); // cold blue-white

	/** A drape's cut beyond its size (FStormWindowSetup's Drape* fields): all one for the linen. */
	struct FDrapeStyle
	{
		float Fold = 1.f;
		float Tie = 0.f;
		UMaterialInterface* Trim = nullptr;
	};

	/** A round cord swept along a path, rings of six, both ends open (they are hidden in what it ties). */
	void AppendDrapeCord(TArray<FVector>& V, TArray<FVector>& N, TArray<int32>& T, const TArray<FVector>& Path, float Radius)
	{
		constexpr int32 Sides = 6;
		FVector Side = FVector::UpVector;
		for (int32 i = 0; i < Path.Num(); ++i)
		{
			const FVector Along = (Path[FMath::Min(i + 1, Path.Num() - 1)] - Path[FMath::Max(i - 1, 0)]).GetSafeNormal();
			Side = (Side - Along * FVector::DotProduct(Side, Along)).GetSafeNormal();
			const FVector Other = FVector::CrossProduct(Along, Side);
			for (int32 k = 0; k < Sides; ++k)
			{
				const float A = 2.f * PI * k / Sides;
				const FVector Out = Side * FMath::Cos(A) + Other * FMath::Sin(A);
				V.Add(Path[i] + Out * Radius);
				N.Add(Out);
			}
		}
		const int32 Base = V.Num() - Path.Num() * Sides;
		for (int32 i = 0; i + 1 < Path.Num(); ++i)
		{
			for (int32 k = 0; k < Sides; ++k)
			{
				const int32 A = Base + i * Sides + k;
				const int32 B = Base + i * Sides + (k + 1) % Sides;
				const int32 C = B + Sides;
				const int32 D = A + Sides;
				// Both windings: the normals are the ring's own, so whichever is kept lights right.
				T.Append({ A, B, C, A, C, D, A, C, B, A, D, C });
			}
		}
	}

	/**
	 * One hanging drape, as a generated surface.
	 *
	 * The sheet is a graph x = f(y, z) in the pivot's space: y runs across the curtain towards the
	 * middle of the window (SignedWidth carries which way that is for this side), z runs down from
	 * the pole, and x is depth, with -x towards the room. Two sine waves of different period give
	 * the folds; their phase drifts with height, because a fold in real cloth does not fall in a
	 * straight line; and their amplitude opens towards the hem, because the top is gathered on the
	 * rings and the bottom is not.
	 *
	 * Where the cloth has gone is decided per column by Keep(), and quads with any corner outside
	 * it are never emitted. That is the whole reason for generating a mesh rather than stacking
	 * slabs: the hem becomes a contour that can wander, double back and thin to a thread, which is
	 * what rotted cloth does and what no arrangement of rectangles can be made to do.
	 */
	UProceduralMeshComponent* BuildDrapeMesh(AActor* Owner, USceneComponent* Pivot, UMaterialInterface* Cloth,
		float SignedWidth, float Length, int32 Seed, const FDrapeStyle& Style = FDrapeStyle(),
		FVector* OutTieFront = nullptr, float WallX = 16.f, FVector* OutTieHook = nullptr)
	{
		if (!Owner || !Pivot)
		{
			return nullptr;
		}

		// A centimetre-ish step in both directions. The first pass was 57 by 81, which puts two and
		// a half centimetres between rows, and every torn edge in the drape came out as a visible
		// staircase: the whole point of generating the mesh is the outline, so the outline is the
		// thing that has to be finer than the eye.
		constexpr int32 Cols = 73;
		constexpr int32 Rows = 121;
		const float TexCm = 34.f;     // RoomSurfaces::Drapery's repeat, since the UVs are ours
		const float Thickness = 0.5f;

		FRandomStream Weave(Seed);

		// Where the hem has gone: three deep bites plus a fine fray. Bites rather than noise alone
		// because damage has to be in one place and absent from another — an evenly wandering edge
		// all the way along reads as a decorative deckle, not as rot.
		struct FBite { float Where; float Width; float Depth; };
		FBite Bites[3];
		for (FBite& Bite : Bites)
		{
			Bite.Where = Weave.FRandRange(0.1f, 0.94f);
			Bite.Width = Weave.FRandRange(0.06f, 0.16f);
			Bite.Depth = Weave.FRandRange(0.2f, 0.6f);
		}

		// And two holes eaten out of the middle of it, with edges torn by the same noise.
		struct FHole { float U; float T; float RU; float RT; };
		FHole Holes[2];
		for (FHole& Hole : Holes)
		{
			Hole.U = Weave.FRandRange(0.18f, 0.86f);
			Hole.T = Weave.FRandRange(0.26f, 0.66f);
			Hole.RU = Weave.FRandRange(0.05f, 0.12f);
			Hole.RT = Weave.FRandRange(0.035f, 0.085f);
		}

		const float Phase = Weave.FRandRange(0.f, 2.f * PI);
		const float Drift = Weave.FRandRange(0.f, 2.f * PI);
		const float Grain = Seed * 0.37f;

		// How much of the hem a column has lost to the bites, apart from the fine fray.
		auto Bitten = [&](float U) -> float
		{
			float Lost = 0.f;
			for (const FBite& Bite : Bites)
			{
				const float D = (U - Bite.Where) / Bite.Width;
				Lost += Bite.Depth * FMath::Exp(-D * D);
			}
			return Lost;
		};

		auto Keep = [&](float U) -> float
		{
			// The finale's house: the curtains hang whole, hemmed straight.
			if (RoomRestore::IsActive())
			{
				return 1.f;
			}
			float Left = 0.99f - 0.05f * FMath::Abs(FMath::PerlinNoise1D(U * 6.1f + Grain));
			Left -= Bitten(U);
			Left -= 0.035f * FMath::Abs(FMath::PerlinNoise1D(U * 29.f + Grain * 3.1f));
			return FMath::Clamp(Left, 0.05f, 1.f);
		};

		// A tied-back drape is gathered in to the cord, a third of its width, and flares out a little
		// below it: the whole width is drawn towards the outer edge (U = 0, at the pivot), so the
		// inner edge sweeps out from the middle of the window in a curve. One straight hang without.
		auto Gather = [&](float T) -> float
		{
			if (Style.Tie <= 0.f)
			{
				return 1.f;
			}
			if (T < Style.Tie)
			{
				return 1.f - 0.7f * FMath::SmoothStep(0.f, 1.f, T / Style.Tie);
			}
			return 0.3f + 0.2f * FMath::SmoothStep(0.f, 1.f, (T - Style.Tie) / FMath::Max(1.f - Style.Tie, 0.01f));
		};

		auto Solid = [&](float U, float T) -> bool
		{
			if (T > Keep(U))
			{
				return false;
			}
			for (const FHole& Hole : RoomRestore::IsActive() ? TArrayView<const FHole>() : TArrayView<const FHole>(Holes))
			{
				const float DU = (U - Hole.U) / Hole.RU;
				const float DT = (T - Hole.T) / Hole.RT;
				const float Edge = 1.f + 0.5f * FMath::PerlinNoise2D(FVector2D(U * 11.f + Grain, T * 11.f));
				if (DU * DU + DT * DT < Edge * Edge)
				{
					return false;
				}
			}
			return true;
		};

		auto Surface = [&](float U, float T) -> FVector
		{
			const float G = Gather(T);
			const float Across = U * FMath::Abs(SignedWidth) * G;
			const float Open = 0.62f + 0.38f * T;                      // gathered at the pole, loose at the hem
			const float Wander = 4.2f * FMath::Sin(T * 2.7f + Drift);  // the fold lines are not plumb
			// Amplitude against period is the whole look of the cloth, and it is easy to get very
			// wrong: the first pass ran six and a half centimetres of swing over a thirteen
			// centimetre period, which is a slope of seventy degrees — corrugated iron, not a
			// drape. Lit by a window it came out as alternating blown-white and black stripes.
			// Two and a bit over seventeen is about forty degrees, which is cloth. Fold scales depth
			// and period together, so heavy velvet keeps the slope and only the folds grow.
			const float F = Style.Fold;
			// Where it is gathered in to the cord, the folds are pushed together and stand out further.
			const float Bunch = Style.Tie > 0.f ? 1.f + 0.6f * FMath::Exp(-FMath::Square((T - Style.Tie) / 0.07f)) : 1.f;
			float Depth = 2.3f * F * Open * Bunch * FMath::Sin((Across / G + Wander) * (2.f * PI / (17.f * F)) + Phase);
			Depth += 1.1f * F * Open * FMath::Sin((Across / G - Wander * 0.6f) * (2.f * PI / (41.f * F)) + Phase * 0.7f);
			// And a little noise on top, because a fold that repeats exactly is a corrugation.
			Depth += 0.9f * F * Open * FMath::PerlinNoise2D(FVector2D(Across / G * 0.085f / F + Grain, T * 2.3f));
			Depth -= 2.4f * T;                                         // the hem hangs away from the wall
			return FVector(Depth, U * SignedWidth * G, -T * Length);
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
				const float T = Row / static_cast<float>(Rows - 1);
				const FVector Point = Surface(U, T);
				const int32 Index = Col * Rows + Row;
				Verts[Index] = Point;
				Verts[Index + Grid] = Point + FVector(Thickness, 0.f, 0.f);
				// Our own UVs, in repeats, so the instance keeps TilingXY at one and the weave
				// runs continuously over the folds instead of per-part like a box does.
				const FVector2D UV(FMath::Abs(Point.Y) / TexCm, (T * Length) / TexCm);
				UVs[Index] = UV;
				UVs[Index + Grid] = UV;
			}
		}

		// Every triangle is emitted both ways round, and the shading normal is chosen explicitly
		// rather than inherited from the winding.
		//
		// This is not belt and braces, it is the bug. Winding decides which side of a triangle the
		// rasteriser keeps, the normal array decides which way the surface is lit, and getting the
		// first of them backwards on a single-sided material means the face the player is looking
		// at is culled and what they see is the sheet behind it — lit, correctly, for a surface
		// facing the window. That is exactly what the drape looked like: bands of blown white
		// where a fold happened to point at the sky and bands of black where it did not, on cloth
		// standing a metre from a lantern. Emitting both windings makes culling a non-question;
		// forcing the normal makes lighting a non-question; and the pair of them costs two extra
		// triangles per quad on an object there are two of in the game.
		auto Face = [&](int32 A, int32 B, int32 C, bool bFacingRoom)
		{
			Tris.Add(A);
			Tris.Add(B);
			Tris.Add(C);
			Tris.Add(A);
			Tris.Add(C);
			Tris.Add(B);

			FVector N = FVector::CrossProduct(Verts[B] - Verts[A], Verts[C] - Verts[A]);
			if ((N.X < 0.f) != bFacingRoom)
			{
				N = -N; // -X is into the room, which is the side the front sheet has to be lit on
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
				const float T0 = Row / static_cast<float>(Rows - 1);
				const float T1 = (Row + 1) / static_cast<float>(Rows - 1);
				if (!Solid(U0, T0) || !Solid(U1, T0) || !Solid(U0, T1) || !Solid(U1, T1))
				{
					continue;
				}

				const int32 A = Col * Rows + Row;
				const int32 B = (Col + 1) * Rows + Row;
				const int32 C = (Col + 1) * Rows + Row + 1;
				const int32 D = Col * Rows + Row + 1;

				Face(A, B, C, /*bFacingRoom*/ true);
				Face(A, C, D, /*bFacingRoom*/ true);
				Face(A + Grid, B + Grid, C + Grid, /*bFacingRoom*/ false);
				Face(A + Grid, C + Grid, D + Grid, /*bFacingRoom*/ false);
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

		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(Owner, MakeUniqueObjectName(Owner, UProceduralMeshComponent::StaticClass(), TEXT("Drape")));
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->AttachToComponent(Pivot, FAttachmentTransformRules::KeepRelativeTransform);
		Mesh->bUseAsyncCooking = false;
		Mesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, TArray<FLinearColor>(), Tangents, /*bCreateCollision*/ false);
		Mesh->SetMaterial(0, Cloth);

		// The trim, as a second section: a braid along the hem and a fringe hanging from it, wherever
		// the hem has survived. Where a bite took the hem away it took the fringe with it, so the gold
		// runs in stretches with the rot between them, which is the damage drawn in the trim.
		if (Style.Trim)
		{
			TArray<FVector> TV;
			TArray<FVector> TN;
			TArray<int32> TT;
			auto Quad = [&](const FVector& A, const FVector& B, const FVector& C, const FVector& D)
			{
				const int32 Base = TV.Num();
				TV.Append({ A, B, C, D });
				const FVector N(-1.f, 0.f, 0.f);
				TN.Append({ N, N, N, N });
				// Both windings, the normal forced to the room: a thread is seen from both sides.
				TT.Append({ Base, Base + 1, Base + 2, Base, Base + 2, Base + 3, Base, Base + 2, Base + 1, Base, Base + 3, Base + 2 });
			};
			const float RowStep = 1.f / (Rows - 1);
			const float Braid = 3.2f / Length;
			FVector PrevHem, PrevTop;
			bool bPrevIntact = false;
			for (int32 Col = 0; Col < Cols; ++Col)
			{
				const float U = Col / static_cast<float>(Cols - 1);
				const bool bIntact = Bitten(U) < 0.02f;
				// The last row of cloth in this column, which is where the quads stopped.
				const float THem = FMath::FloorToFloat(Keep(U) / RowStep) * RowStep;
				const FVector Hem = Surface(U, THem) + FVector(-0.4f, 0.f, 0.f);
				const FVector Top = Surface(U, FMath::Max(THem - Braid, 0.f)) + FVector(-0.4f, 0.f, 0.f);
				if (bIntact)
				{
					if (bPrevIntact)
					{
						Quad(PrevTop, Top, Hem, PrevHem);
					}
					// A thread of the fringe at every column, its length wandering, every so often one
					// gone; a heavier tassel-end every sixth.
					const uint32 H = (uint32)(Col * 2654435761u + (uint32)Seed * 40503u);
					if ((H >> 8) % 9 != 0)
					{
						const float Drop = (Col % 6 == 0 ? 11.f : 7.5f) + ((H >> 12) % 100) * 0.02f;
						const float W = Col % 6 == 0 ? 0.9f : 0.45f;
						const FVector Sway(-0.3f * ((H >> 4) % 3), ((H >> 16) % 5 - 2) * 0.15f, 0.f);
						Quad(Hem + FVector(0.f, -W * 0.5f, 0.f), Hem + FVector(0.f, W * 0.5f, 0.f),
							Hem + Sway + FVector(0.f, W * 0.5f, -Drop), Hem + Sway + FVector(0.f, -W * 0.5f, -Drop));
					}
				}
				PrevHem = Hem;
				PrevTop = Top;
				bPrevIntact = bIntact;
			}
			// The tieback cord: from its hook on the wall beside the drape's outer edge, across the front
			// of the gathered cloth a finger in front of its folds, round its inner edge, back across
			// behind it and home to the hook. Swept along the cloth's own surface at the tie, so it
			// hugs every fold instead of standing round them as a hoop.
			if (Style.Tie > 0.f)
			{
				const float Out = -1.6f;
				const float Sag = 0.035f;
				TArray<FVector> Path;
				const FVector Hook(WallX - 1.f, -FMath::Sign(SignedWidth) * 5.f, -Style.Tie * Length + 3.f);
				Path.Add(Hook);
				constexpr int32 Steps = 24;
				for (int32 k = 0; k <= Steps; ++k)
				{
					const float U = k / static_cast<float>(Steps);
					// A cord drawn round a gather sits a little lower at the front, where it is pulled.
					Path.Add(Surface(U, Style.Tie + Sag * FMath::Sin(PI * U)) + FVector(Out - 1.2f, 0.f, 0.f));
				}
				for (int32 k = Steps; k >= 0; --k)
				{
					const float U = k / static_cast<float>(Steps);
					Path.Add(Surface(U, Style.Tie) + FVector(Thickness + 1.4f, 0.f, 0.f));
				}
				Path.Add(Hook);
				AppendDrapeCord(TV, TN, TT, Path, 0.75f);
				if (OutTieFront)
				{
					*OutTieFront = Surface(0.5f, Style.Tie + Sag) + FVector(Out - 2.f, 0.f, 0.f);
				}
				if (OutTieHook)
				{
					*OutTieHook = Hook;
				}
			}
			if (TV.Num() > 0)
			{
				Mesh->CreateMeshSection_LinearColor(1, TV, TT, TN, TArray<FVector2D>(), TArray<FLinearColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
				Mesh->SetMaterial(1, Style.Trim);
			}
		}
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		Owner->AddInstanceComponent(Mesh);
		return Mesh;
	}
}

AStormWindowActor::AStormWindowActor()
{
	PrimaryActorTick.bCanEverTick = true;

	StormRoot = CreateDefaultSubobject<USceneComponent>(TEXT("StormRoot"));
	SetRootComponent(StormRoot);
	StormRoot->SetMobility(EComponentMobility::Movable);

	// One directional light, not two. A second one makes the renderer pick arbitrarily which is
	// "the" light for volumetric fog and translucency, and complain about it on screen. So the
	// storm's constant overcast glow is the same light as the lightning, just at its floor value.
	LightningLight = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("LightningLight"));
	LightningLight->SetupAttachment(StormRoot);
	LightningLight->SetMobility(EComponentMobility::Movable);
	LightningLight->SetIntensity(StormAmbientLux);
	LightningLight->SetLightColor(LightningColor);
	LightningLight->SetCastShadows(true); // the whole point: hard, long shadows thrown across the room
	// The light forward shading, the glass and the fog use, over the house's moonlight (which is on
	// the outside's lighting channel only: AMansionExteriorActor).
	LightningLight->SetForwardShadingPriority(1);

	LightningGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("LightningGlow"));
	LightningGlow->SetupAttachment(StormRoot);
	LightningGlow->SetMobility(EComponentMobility::Movable);
	LightningGlow->SetIntensityUnits(ELightUnits::Candelas);
	LightningGlow->SetIntensity(0.f);
	LightningGlow->SetLightColor(LightningColor);
	LightningGlow->SetAttenuationRadius(2400.f);
	LightningGlow->SetCastShadows(false); // pure fill; the directional light already owns the shadows

	SkyPortal = CreateDefaultSubobject<URectLightComponent>(TEXT("SkyPortal"));
	SkyPortal->SetupAttachment(StormRoot);
	SkyPortal->SetMobility(EComponentMobility::Movable);
	SkyPortal->SetIntensityUnits(ELightUnits::Candelas);
	// Cold, and a long way from white: everything the storm lights has to read as the opposite of
	// the lantern, which is the room's whole colour idea.
	SkyPortal->SetLightColor(FLinearColor(0.40f, 0.55f, 0.88f));
	SkyPortal->SetCastShadows(true);
	// Nearly fully open. Narrowing the barn doors keeps light off the side walls — including the
	// door wall, which is the one the window is supposed to be printing itself onto.
	SkyPortal->SetBarnDoorAngle(88.f);
}

void AStormWindowActor::Configure(const FStormWindowSetup& InSetup)
{
	Setup = InSetup;
}

float AStormWindowActor::GetWindGust() const
{
	// One shared noise curve: a slow swell with a faster ripple on top, so gusts arrive in waves
	// instead of jittering. Remapped from Perlin's [-1,1] into [0,1].
	const float Swell = FMath::PerlinNoise1D(ElapsedTime * 0.23f);
	const float Ripple = FMath::PerlinNoise1D(ElapsedTime * 1.15f + 31.7f);
	return FMath::Clamp((Swell * 0.72f + Ripple * 0.28f) * 0.5f + 0.5f, 0.f, 1.f);
}

void AStormWindowActor::BeginPlay()
{
	Super::BeginPlay();

	// A follower gets its own seed, so its holes are not the lead's shapes (which panes are
	// broken is chosen in BuildWindow). A second follower brings one of its own in the setup.
	Random.Initialize(Setup.Seed != 0 ? Setup.Seed : (Lead ? 20260923 : 20260918));

	BuildWindow();
	if (Lead)
	{
		// The lead's directional light already lights the whole world; a second one is the thing
		// SetLead exists to avoid. Hidden rather than destroyed, so nothing else needs a case for it.
		LightningLight->SetVisibility(false);
		// The ground, the forest and the sky are the lead's, one of each for the whole house
		// (AStormForestActor). What a window with a view of its own still brings is its rain, which
		// falls in a band in front of the glass it is seen through.
		if (Setup.bOwnView || Setup.bOwnTrees)
		{
			BuildRain();
		}
	}
	else
	{
		BuildRain();
		FActorSpawnParameters Params;
		Params.Owner = this;
		Forest = GetWorld()->SpawnActor<AStormForestActor>(AStormForestActor::StaticClass(), FTransform::Identity, Params);
	}

	const float WindowCenterZ = (Setup.SillHeight + Setup.TopHeight) * 0.5f;

	// Aimed low and across rather than steeply down. The angle is chosen so the beam comes through
	// the opening and lands on the door wall as a bright, muntin-barred rectangle — that patch is
	// the composition's second subject — and so everything standing on the floor throws a long
	// shadow away from the window instead of a short one under itself.
	const FRotator StrikeAim(-13.f, 122.f, 0.f);
	LightningLight->SetRelativeRotation(StrikeAim);
	LightningGlow->SetRelativeLocation(FVector(220.f, 0.f, WindowCenterZ + 60.f));

	// The sky, filling the opening from just outside the glass. Sized to the hole in the wall, so
	// the light arriving in the room is exactly the shape of the window.
	SkyPortal->SetRelativeLocation(FVector(Setup.WallThickness * 0.5f + 16.f, 0.f, WindowCenterZ));
	SkyPortal->SetRelativeRotation(FRotator(0.f, 180.f, 0.f)); // emits along its own +X, so it faces the room
	SkyPortal->SetSourceWidth(Setup.OpeningWidth);
	SkyPortal->SetSourceHeight(Setup.TopHeight - Setup.SillHeight);
	SkyPortal->SetAttenuationRadius(2000.f);
	SkyPortal->SetIntensity(SkyPortalCandelas * Setup.PortalScale);

	if (Lead && Setup.bOwnView)
	{
		// The lead's directional light is on the far side of the house and cannot come in through
		// this window, so the long shadows a strike throws have to come from here. A point light
		// twenty metres out and well up is near enough to parallel over the width of a room that
		// the shadows read as the sky's, and far enough that they are long. Moved every strike
		// (FollowOwnView), so no two flashes lay the window across the stairs the same way.
		LightningGlow->SetCastShadows(true);
		LightningGlow->SetAttenuationRadius(6000.f);
		LightningGlow->SetRelativeLocation(FVector(2000.f, 0.f, WindowCenterZ + 700.f));
	}

	TimeUntilNextStrike = Random.FRandRange(2.5f, 4.5f); // one early strike, while the player is still getting oriented
}

void AStormWindowActor::BuildWindow()
{
	FRoomBuilder Build(this, StormRoot);

	// The joinery is painted, not bare timber. It is the palest thing in the room and the only
	// set of straight lines left in it, which is what makes the window read as a window from
	// across the floor — before the lightning shows anything of what is behind it.
	UMaterialInstanceDynamic* PaintMat = Build.Flat(RoomPalette::PaintedTrim, 0.62f);
	UMaterialInstanceDynamic* PaintWornMat = Build.Flat(RoomPalette::PaintedTrim * 0.55f, 0.82f);
	// Thin and nearly clear head-on. The grime is still there in the roughness, but the panes have
	// to be *seen through* — the trees, the rain and the bolt behind them are the point of the
	// window, and at a quarter opacity the glass was a sheet of frost with a view painted on it.
	//
	// REVERSED back to these values. They were taken down to 0.055 and 0.03 on the reading that
	// the sheen was washing the view out; it was not — the panes were fine and the broken ones
	// were black for an unrelated reason, and clearing the glass this far only took the window's
	// dirt with it. A pane of glass in a house like this is meant to be *nearly* clear.
	UMaterialInstanceDynamic* GlassMat = Build.Glass(FLinearColor(0.10f, 0.13f, 0.16f), 0.12f, 0.05f);
	if (GlassMat)
	{
		GlassMat->SetScalarParameterValue(TEXT("RoughnessSmear"), 0.20f);
	}
	// The fracture on the starred pane, carried on a sheet laid over the glass.
	//
	// The network itself is baked by Tools/make_glass_crack.py, and it took three goes to get
	// here. It was bars twice, and both times the answer was the same object with a different
	// colour on it: a bar has to be thick enough to render, and anything thick enough to render
	// shows its side from everywhere but dead ahead. Then it was drawn in the material from the
	// contour of a noise field — the trick that draws the cracks in the plaster and the cobwebs in
	// the corners — and it came out a scribble, because a noise contour is a smooth curve that
	// wanders, loops and doubles back, and knows nothing about where the stone hit.
	//
	// What the eye reads as broken glass is straightness and a common origin, and that is a thing
	// a generator can lay out and a material graph cannot.
	//
	// Dim, and ROUGH. The first pass had it near-white at a polished 0.16 roughness, on the
	// reasoning that a fracture in glass is glass — and it came back a star drawn in chalk, with
	// a bloom around the impact, because a mirror-smooth surface a metre in front of a sky portal
	// mirrors the sky portal. The physics runs the other way: a fracture face is conchoidal and
	// microscopically rough, which is the whole reason a crack is visible at all. Polish it and it
	// would disappear. Rough, and held under the brightness the bloom picks up, it is a hairline
	// again instead of a stroke of paint with a glow round it.
	//
	// The tint is then the balance between those two failures, and it is set high rather than low:
	// this pane is looked at from across the room far more often than from arm's length, and at
	// that distance the mip chain is averaging a sub-pixel line into the glass around it. A split
	// that is honest about its width and its brightness at the same time is not there at all.
	UMaterialInstanceDynamic* CrackMat = Build.GlassCrack(
		FLinearColor(0.38f, 0.40f, 0.44f), /*Opacity*/ 0.95f, /*Haze*/ 0.16f, /*Roughness*/ 0.45f);

	// Both of these were near-neutral tints on photographs that are not neutral — rough_linen is a
	// blue linen and green_metal_rust is a sheet of green paint — and a tint multiplies rather than
	// neutralises, so the curtains hung blue and the bars read green. See ARoomDressingActor's
	// material block for the measurements these come from.
	//
	// Grey, and worked backwards from the photograph rather than picked. rough_linen sits at
	// linear (0.283, 0.407, 0.612), so a tint of (0.268, 0.184, 0.118) lands the cloth on
	// (0.076, 0.075, 0.072) — a grey that stays grey, and a shade under the plaster, because a
	// curtain is the dirtiest soft thing in a room like this. The old value was a third of that
	// and brown, so what hung at the window was two near-black slabs with no light on them to
	// show any weave at all.
	UMaterialInstanceDynamic* ClothMat = Build.Surface(Setup.CurtainSurface ? *Setup.CurtainSurface : RoomSurfaces::Drapery, Setup.CurtainTint, 1.18f);
	if (ClothMat)
	{
		// The drape generates its own UVs, already in repeats, so this instance must not scale
		// them a second time. Only the generated mesh uses it directly — the hanging threads go
		// through Add(), which derives its own tiled instance per part and leaves this one alone.
		ClothMat->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(1.f, 1.f, 0.f, 1.f));
		ClothMat->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(0.f, 0.f, 0.f, 1.f));
	}
	UMaterialInstanceDynamic* IronMat = Build.Surface(RoomSurfaces::RustedIron, FLinearColor(0.635f, 0.336f, 0.527f));

	const float Height = Setup.TopHeight - Setup.SillHeight;
	const float CenterZ = (Setup.SillHeight + Setup.TopHeight) * 0.5f;
	const float HalfWidth = Setup.OpeningWidth * 0.5f;
	const float InnerX = -Setup.WallThickness * 0.5f; // the room-side face of the wall
	const float SashX = 1.f;                          // the sash sits mid-reveal, glass roughly in the wall plane

	// Everything that is the window itself. Skipped for an opening glazed by whoever spawned
	// this (see FStormWindowSetup::bGlazed) — only the curtains and the world outside are left.
	if (Setup.bGlazed)
	{
		// The reveal. The wall is twenty centimetres thick, so the opening is a short tunnel, and
		// lining it is what gives the window depth instead of the look of a rectangle cut in card.
		const float Lining = RevealLining;
		Build.Box(FVector(0.f, -HalfWidth - Lining * 0.5f, CenterZ), FRotator::ZeroRotator, FVector(Setup.WallThickness + 2.f, Lining, Height + Lining * 2.f), PaintMat);
		Build.Box(FVector(0.f, HalfWidth + Lining * 0.5f, CenterZ), FRotator::ZeroRotator, FVector(Setup.WallThickness + 2.f, Lining, Height + Lining * 2.f), PaintMat);
		Build.Box(FVector(0.f, 0.f, Setup.TopHeight + Lining * 0.5f), FRotator::ZeroRotator, FVector(Setup.WallThickness + 2.f, Setup.OpeningWidth + Lining * 2.f, Lining), PaintMat);

		// The inner sill, projecting into the room and tilted a degree to shed water it has not had
		// to shed in years. Deep enough to stand things on: it is where the key sits.
		// Its back edge is 3 past the wall's middle, under the sash; its front is InnerSillProud
		// into the room (the default is the 33 it always had).
		const float SillBack = 3.f;
		const float SillFront = InnerX - Setup.InnerSillProud;
		Build.Box(FVector((SillBack + SillFront) * 0.5f, 0.f, Setup.SillHeight - 3.f), FRotator(-1.5f, 0.f, 0.f), FVector(SillBack - SillFront, Setup.OpeningWidth + 24.f, 6.f), PaintMat);
		if (Setup.InnerSillProud >= 20.f)
		{
			Build.Box(FVector(InnerX - 20.f, 0.f, Setup.SillHeight - 9.f), FRotator::ZeroRotator, FVector(4.f, Setup.OpeningWidth + 18.f, 7.f), PaintWornMat, /*bBlockingCollision*/ false);
		}

		// Sash: the perimeter, then the muntin grid that divides it into small panes. The grid is the
		// point of the whole assembly — it is the pattern the storm prints across the far wall.
		const int32 Cols = FMath::Max(1, Setup.PaneColumns);
		const int32 Rows = 4;
		const float SashW = 7.f;
		const float MuntinW = 2.6f;
		const float SashDepth = 5.f;

		Build.Box(FVector(SashX, 0.f, Setup.SillHeight + SashW * 0.5f), FRotator::ZeroRotator, FVector(SashDepth, Setup.OpeningWidth, SashW), PaintMat);
		Build.Box(FVector(SashX, 0.f, Setup.TopHeight - SashW * 0.5f), FRotator::ZeroRotator, FVector(SashDepth, Setup.OpeningWidth, SashW), PaintMat);
		Build.Box(FVector(SashX, -HalfWidth + SashW * 0.5f, CenterZ), FRotator::ZeroRotator, FVector(SashDepth, SashW, Height), PaintMat);
		Build.Box(FVector(SashX, HalfWidth - SashW * 0.5f, CenterZ), FRotator::ZeroRotator, FVector(SashDepth, SashW, Height), PaintMat);

		const float InnerWidth = Setup.OpeningWidth - SashW * 2.f;
		const float InnerHeight = Height - SashW * 2.f;
		const float CellW = (InnerWidth - MuntinW * (Cols - 1)) / Cols;
		const float CellH = (InnerHeight - MuntinW * (Rows - 1)) / Rows;
		const float FirstY = -InnerWidth * 0.5f + CellW * 0.5f;
		const float FirstZ = Setup.SillHeight + SashW + CellH * 0.5f;

		auto CellCenter = [&](int32 Col, int32 Row)
		{
			return FVector2D(FirstY + Col * (CellW + MuntinW), FirstZ + Row * (CellH + MuntinW));
		};

		for (int32 Col = 1; Col < Cols; ++Col)
		{
			const float Y = FirstY + (Col - 0.5f) * (CellW + MuntinW);
			Build.Box(FVector(SashX, Y, CenterZ), FRotator::ZeroRotator, FVector(SashDepth - 1.f, MuntinW, InnerHeight), PaintMat, /*bBlockingCollision*/ false);
		}
		for (int32 Row = 1; Row < Rows; ++Row)
		{
			const float Z = FirstZ + (Row - 0.5f) * (CellH + MuntinW);
			// The middle one is the meeting rail where the two sashes overlap, so it is heavier than
			// the muntins above and below it.
			const bool bMeetingRail = (Row == Rows / 2);
			Build.Box(FVector(SashX, 0.f, Z), FRotator::ZeroRotator,
				FVector(SashDepth - (bMeetingRail ? 0.f : 1.f), InnerWidth, bMeetingRail ? MuntinW * 2.4f : MuntinW),
				PaintMat, /*bBlockingCollision*/ false);
		}

		// Glass. Two panes are gone — that is where the wind and the rain get in, and where the glass
		// lying on the boards below came from — and one has taken a knock without letting go.
		//
		// Every pane is generated, because a hole in a pane has to be an *outline*: any arrangement of
		// boxes around an opening leaves the opening with straight inner edges, and a straight edge is
		// the one thing a pane that has been hit does not have.
		// Which panes, not only the shape of the holes, has to differ on a follower: the seed alone
		// only reshapes the holes, and two windows broken in the same two places read as one prop.
		FIntPoint BlownPanes[2] = { Lead ? FIntPoint(3, 1) : FIntPoint(0, 2), Lead ? FIntPoint(1, 0) : FIntPoint(2, 3) };
		FIntPoint CrackedPane = Lead ? FIntPoint(2, 2) : FIntPoint(1, 1);
		// A window given its own seed picks its own panes too: the living room has three followers in
		// one wall, and three sashes broken in the same three places side by side read as one prop
		// three times. Three distinct cells, drawn from the window's own stream.
		if (Setup.Seed != 0)
		{
			TArray<FIntPoint> Cells;
			for (int32 Col = 0; Col < Cols; ++Col)
			{
				for (int32 Row = 0; Row < Rows; ++Row)
				{
					Cells.Add(FIntPoint(Col, Row));
				}
			}
			for (FIntPoint* Pick : { &BlownPanes[0], &BlownPanes[1], &CrackedPane })
			{
				*Pick = Cells[Random.RandRange(0, Cells.Num() - 1)];
				Cells.Remove(*Pick);
			}
		}

		for (int32 Col = 0; Col < Cols; ++Col)
		{
			for (int32 Row = 0; Row < Rows; ++Row)
			{
				const FVector2D Center = CellCenter(Col, Row);
				const FIntPoint Cell(Col, Row);
				const bool bBlown = (BlownPanes[0] == Cell) || (BlownPanes[1] == Cell);
				const bool bCracked = (Cell == CrackedPane);

				// Only the blown panes are damaged in the mesh, and only by losing glass. Splits were
				// cut into every pane for a while, and sixteen cracked panes is not a broken window,
				// it is a texture — it takes the two holes and the one starred pane down with it.
				// Damage is worth what it is worth by being somewhere and not everywhere.
				FPaneDamage Damage;
				if (bBlown && !RoomRestore::IsActive())
				{
					Damage.BreakAt = FVector2D(Random.FRandRange(0.34f, 0.66f), Random.FRandRange(0.32f, 0.68f));
					Damage.HoleRadiusCm = FMath::Min(CellW, CellH) * Random.FRandRange(0.34f, 0.46f);
				}

				// Local X runs up the pane and local Y across it, which is what the pitch is for.
				Build.Pane(
					FVector(SashX, Center.X, Center.Y), FRotator(90.f, 0.f, 0.f),
					FVector2D(CellH + 1.f, CellW + 1.f),
					Damage, Random.RandRange(1, 90000), GlassMat);

				if (bCracked && !RoomRestore::IsActive())
				{
					// One sheet, laid a centimetre in front of the glass, SQUARE and centred on the
					// impact. The crack map covers a square patch of glass so that the star lands on
					// a pane of any proportion without coming out elliptical — stretch this sheet to
					// the pane's own 5:3 and the network turns into an oval, which nothing that has
					// ever been hit looks like. Square on the pane's height means the splits running
					// up and down leave the glass at the muntin, the way a crack does when it reaches
					// the frame, and the ones running across have room to die out in open glass.
					//
					// The impact is a hand's width off the middle of the pane, because a break in the
					// exact centre of a rectangle is the one place it reads as decoration. Off-centre
					// across only: the sheet is as tall as the pane, so moving it up or down would
					// hang it over the muntin.
					//
					// Square on the pane's SHORTER side, and the offset held so the sheet never
					// crosses the muntin: the corridor's panes stand upright (~35 x 47), and a
					// sheet as tall as one of those is wider than it.
					//
					// A plane rather than a thin box, because a box has four rims the alpha never
					// touches — that is what left a rectangle of pale sticks hanging in every ceiling
					// corner when the cobwebs were slabs.
					const float Sheet = FMath::Min(CellW, CellH);
					const float ImpactY = Center.X - FMath::Min(CellW * 0.13f, (CellW - Sheet) * 0.5f);
					if (UStaticMeshComponent* Fracture = Build.Add(FRoomShapes::Plane(),
						FVector(SashX - 1.f, ImpactY, Center.Y), FRotator(90.f, 0.f, 0.f),
						FVector(Sheet, Sheet, 1.f), CrackMat, /*bBlockingCollision*/ false))
					{
						// What should print on the far wall is the muntin grid, as with the panes.
						Fracture->SetCastShadow(false);
					}
				}
			}
		}
	}

	// Curtain pole and its brackets. Iron, and long out of true.
	const float PoleZ = Setup.TopHeight + 20.f;
	const float PoleX = InnerX - Setup.PoleProud;
	Build.Cyl(FVector(PoleX, 0.f, PoleZ), FRotator(0.f, 0.f, 90.f), FVector(3.f, 3.f, Setup.OpeningWidth + 86.f), IronMat, /*bBlockingCollision*/ false);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float SideSign = Side == 0 ? -1.f : 1.f;
		Build.Sph(FVector(PoleX, SideSign * (HalfWidth + 44.f), PoleZ), 7.f, IronMat);
		const FVector Bracket(PoleX + 8.f, SideSign * (HalfWidth + 38.f), PoleZ);
		Build.Box(Bracket, FRotator::ZeroRotator, FVector(18.f, PoleBracketSection, PoleBracketSection), IronMat, /*bBlockingCollision*/ false);
		// The bracket runs back to within a few centimetres of the plaster, for whoever lays decals on
		// that wall (GetPoleBrackets).
		PoleBrackets.Add(StormRoot->GetComponentTransform().TransformPosition(Bracket));
	}

	// The curtains, and they are the one thing in this room that cannot be made out of boxes.
	//
	// Every version before this was a rank of slabs: five, then nine, with alternating depths to
	// fake the light and shade of hanging folds and a ragged run of lengths to fake a rotted hem.
	// It is a good trick for a thing seen once across a dark room and it does not survive being
	// looked at, because every silhouette in it is still a straight line and every surface in it
	// is still flat. Cloth has neither. A drape is a *curved* surface — the fold is a continuous
	// wave that wanders as it falls and opens towards the hem — and where it has rotted through,
	// the edge is a torn contour, not a cut.
	//
	// So it is a generated mesh: a grid across the width and down the length, displaced in depth
	// by two sine waves of different period, with a per-column survival fraction that decides
	// where the hem has gone and two holes eaten out of the middle. Quads whose corners are not
	// all still cloth are simply never emitted, which is what makes the tear an outline rather
	// than a shape somebody drew. At fifty-seven by eighty-one the grid steps are about a
	// centimetre, so nothing in the torn edge reads as a stair.
	//
	// Both faces are generated, half a centimetre apart. M_RoomSurface is single-sided — it is
	// built for walls, which have nothing behind them — and half of what the player sees of these
	// is the back of the drape against the window.
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float SideSign = Side == 0 ? -1.f : 1.f;

		USceneComponent* Pivot = NewObject<USceneComponent>(this, MakeUniqueObjectName(this, USceneComponent::StaticClass(), TEXT("CurtainPivot")));
		Pivot->SetMobility(EComponentMobility::Movable);
		Pivot->AttachToComponent(StormRoot, FAttachmentTransformRules::KeepRelativeTransform);
		// The pivot is the pole, so the drape swings from its top edge like real hanging cloth.
		Pivot->SetRelativeLocation(FVector(PoleX, SideSign * (HalfWidth + 16.f), PoleZ - 4.f));
		Pivot->RegisterComponent();
		AddInstanceComponent(Pivot);

		FRoomBuilder CurtainBuild(this, Pivot);

		// One drape is longer than the other; nothing in this house is a matched pair any more.
		// The width runs towards the middle of the window, which is local -SideSign. Floor-length
		// drapes stop a fringe's length short of the boards.
		const float DrapeLength = Setup.bDrapeToFloor ? PoleZ - 4.f - 12.f : (Height + 30.f) * (Side == 0 ? 1.f : 0.88f);
		// Tied back a little higher on one side than the other, unless that side's cord has gone.
		const bool bTied = Setup.DrapeTie > 0.f && Setup.DrapeTieGone != Side;
		FDrapeStyle Style;
		Style.Fold = Setup.DrapeFold;
		Style.Tie = bTied ? Setup.DrapeTie + (Side == 0 ? 0.f : 0.035f) : 0.f;
		Style.Trim = Setup.CurtainTrim;
		// The tears come from the drape's own seed, not from Random, so a window with a seed of its own
		// has to carry it in here too or its curtains are torn exactly where every other window's are.
		FVector TieFront = FVector::ZeroVector;
		FVector Hook = FVector::ZeroVector;
		BuildDrapeMesh(this, Pivot, ClothMat, -SideSign * Setup.DrapeWidth, DrapeLength, (Side == 0 ? 1104 : 1955) + Setup.Seed % 100003, Style,
			&TieFront, Setup.PoleProud, &Hook);
		if (Style.Trim && Style.Tie > 0.f)
		{
			// Where the cord is made fast on the wall, for whoever lays decals on that wall (GetTieHooks).
			TieHooks.Add(Pivot->GetComponentTransform().TransformPosition(Hook));
		}

		// A few threads still hanging where the hem tore away. These are boxes and have every
		// right to be: a thread is a straight thin thing, which is the one shape a box is honest
		// about. Not on a tied-back drape, whose cloth is drawn away from where they would hang;
		// the numbers are drawn all the same.
		for (int32 i = 0; i < 5; ++i)
		{
			const float Hang = Random.FRandRange(7.f, 30.f);
			// Drawn in the order MSVC evaluated them when they were arguments of the Box() call, and
			// of the constructors inside it: right to left at both levels, so the size (its Y before
			// its X), then the turn, then the place (Z, Y, X). Checked against a test build of the old
			// call; every window's threads stay where they were.
			const float SizeY = Random.FRandRange(0.8f, 2.4f);
			const float SizeX = Random.FRandRange(0.6f, 1.8f);
			const FVector Size(SizeX, SizeY, Hang);
			const FRotator Turn(0.f, 0.f, Random.FRandRange(-11.f, 11.f));
			const float AtZ = Random.FRandRange(0.42f, 0.9f);
			const float AtY = Random.FRandRange(4.f, 58.f);
			const float AtX = Random.FRandRange(-5.f, 2.f);
			const FVector At(AtX, -SideSign * AtY, -DrapeLength * AtZ - Hang * 0.5f);
			if (Style.Tie <= 0.f && !Setup.bDrapeToFloor && !RoomRestore::IsActive())
			{
				CurtainBuild.Box(At, Turn, Size, ClothMat, /*bBlockingCollision*/ false);
			}
		}

		// The tieback's tassel, hanging off the front of the cord (the cord itself is swept round the
		// cloth in BuildDrapeMesh). Where a side's cord has given way the drape just hangs loose: the
		// cord and tassel lying on the boards under it were taken out on the user's notes.
		//
		// The tassel's twist is drawn on every trimmed drape, tied or not, so a side whose cord has
		// gone still takes its number and nothing drawn after it moves (a skipped placement still
		// draws all its numbers, 09-29). Windows without trim draw nothing here, as before.
		const float Twist = Setup.CurtainTrim ? Random.FRandRange(-4.f, 4.f) : 0.f;
		if (Setup.CurtainTrim && bTied)
		{
			// A skirt of threads, a waist, a ball, a knot: a lathe from the skirt's hem up to the knot.
			TArray<FVector2D> Tassel;
			Tassel.Add(FVector2D(0.f, 0.f));
			Tassel.Add(FVector2D(4.4f, 0.3f));
			Tassel.Add(FVector2D(3.9f, 5.f));
			Tassel.Add(FVector2D(3.0f, 12.f));
			Tassel.Add(FVector2D(1.8f, 14.f));
			Tassel.Add(FVector2D(1.3f, 15.f));
			Tassel.Add(FVector2D(2.4f, 16.5f));
			Tassel.Add(FVector2D(2.1f, 19.f));
			Tassel.Add(FVector2D(0.8f, 20.5f));
			Tassel.Add(FVector2D(0.f, 21.f));
			// Built on the pivot, so it swings with the cloth it hangs from.
			CurtainBuild.Cyl(TieFront - FVector(0.f, 0.f, 5.f), FRotator::ZeroRotator, FVector(0.8f, 0.8f, 10.f), Setup.CurtainTrim, false);
			CurtainBuild.Lathe(TieFront - FVector(0.f, 0.f, 10.f + 21.f), FRotator(0.f, 0.f, Twist), Tassel, 16, Setup.CurtainTrim, 34.f);
		}

		// Damp, in the cloth rather than on it. Aimed along +X, which is into the front faces of
		// the folds, and the projection only reaches nine centimetres — far short of the glass.
		// On the pivot, so the stains swing with the curtain they are in.
		for (int32 Bloom = 0; Bloom < 3; ++Bloom)
		{
			CurtainBuild.Stain(
				RoomSurfaces::Damp,
				FVector(-11.f, -SideSign * Random.FRandRange(2.f, 52.f), -Random.FRandRange(20.f, DrapeLength * 0.8f)),
				FRotator(0.f, 0.f, Random.FRandRange(0.f, 360.f)),
				FVector2D(Random.FRandRange(34.f, 76.f), Random.FRandRange(30.f, 64.f)),
				FLinearColor(0.130f, 0.098f, 0.070f),
				Random.FRandRange(0.35f, 0.6f),
				1.f,
				1.2f);
		}

		Curtains.Add(Pivot);
		// A floor-length drape swung sideways from the pole carries its hem a third of a metre along
		// the wall, into whatever stands between the windows (the library's record cabinet and bust
		// column). A tied-back one is held by its cord, whose hook is part of the swinging mesh: it
		// only shivers. A loose one billows into the room, the way a gust through the glass pushes it.
		if (bTied)
		{
			CurtainSwing.Add(FVector2D(0.12f, 0.f));
		}
		else if (Setup.bDrapeToFloor)
		{
			CurtainSwing.Add(FVector2D(0.f, 0.6f));
		}
		else
		{
			CurtainSwing.Add(FVector2D(1.f, 0.f));
		}
	}
}

void AStormWindowActor::BuildRain()
{
	FRoomBuilder Build(this, StormRoot);

	// Rain as instanced slivers rather than a particle system: Niagara systems are Content Browser
	// assets and this project builds everything from code. A few hundred streaks in the window's
	// cone of view is enough — the player only ever sees rain framed by the opening.
	UMaterialInstanceDynamic* RainMat = Build.Flat(RoomPalette::Rain, 0.1f, 0.f);
	RainInstances = Build.Instances(FRoomShapes::Cube(), RainMat);
	if (!RainInstances)
	{
		return;
	}

	RainPositions.Reserve(RainDropCount);
	RainSpeeds.Reserve(RainDropCount);

	for (int32 i = 0; i < RainDropCount; ++i)
	{
		const FVector Position(Random.FRandRange(120.f, 1500.f), Random.FRandRange(-900.f, 900.f), Random.FRandRange(-40.f, 800.f));
		RainPositions.Add(Position);
		RainSpeeds.Add(Random.FRandRange(1300.f, 2000.f));

		// Slanted along the wind and stretched into a streak — the shape a falling drop makes on screen.
		const FTransform DropTransform(FRotator(0.f, 0.f, -18.f), Position, FVector(0.008f, 0.008f, Random.FRandRange(0.28f, 0.62f)));
		RainInstances->AddInstance(DropTransform);
	}
}

void AStormWindowActor::TickCurtains(float DeltaTime)
{
	const float Gust = GetWindGust();

	for (int32 i = 0; i < Curtains.Num(); ++i)
	{
		USceneComponent* Pivot = Curtains[i];
		if (!Pivot)
		{
			continue;
		}

		// Cloth lags the gust and overshoots slightly. Sampling the same noise at a different rate
		// gives that without a cloth sim.
		const float Lag = FMath::PerlinNoise1D(ElapsedTime * 0.9f + i * 13.3f) * 0.5f + 0.5f;
		// Degrees at the pole, so a little goes a long way down two metres of hanging cloth.
		const float Swing = FMath::Lerp(0.8f, 5.5f, Gust) * FMath::Lerp(0.6f, 1.f, Lag);
		const float Sway = FMath::Sin(ElapsedTime * 1.4f + i * 2.1f) * 2.5f;
		const FVector2D Scale = CurtainSwing.IsValidIndex(i) ? CurtainSwing[i] : FVector2D(1.f, 0.f);
		// Negative pitch takes the hem to local -X, which is into the room.
		Pivot->SetRelativeRotation(FRotator(-Swing * Scale.Y, Sway, Swing * Scale.X * (i == 0 ? 1.f : -1.f)));
	}
}

void AStormWindowActor::TickRain(float DeltaTime)
{
	if (!RainInstances || RainPositions.Num() == 0)
	{
		return;
	}

	const float Gust = GetWindGust();
	const float WindDrift = FMath::Lerp(180.f, 620.f, Gust);
	const float Slant = FMath::Lerp(-10.f, -30.f, Gust);

	// Reused across frames rather than rebuilt: four hundred-odd transforms allocated and thrown
	// away every tick is a heap churn nothing in this scene has any use for. Reset keeps the slack.
	RainTransforms.Reset(RainPositions.Num());

	for (int32 i = 0; i < RainPositions.Num(); ++i)
	{
		FVector& Position = RainPositions[i];
		Position.Z -= RainSpeeds[i] * DeltaTime;
		Position.Y -= WindDrift * DeltaTime;

		// Recycle from the top once a drop lands or blows out of the band, keeping the count fixed.
		if (Position.Z < -40.f || Position.Y < -950.f)
		{
			Position.X = Random.FRandRange(120.f, 1500.f);
			Position.Y = Random.FRandRange(-200.f, 950.f);
			Position.Z = Random.FRandRange(700.f, 900.f);
		}

		RainTransforms.Add(FTransform(FRotator(0.f, 0.f, Slant), Position, FVector(0.008f, 0.008f, 0.45f)));
	}

	RainInstances->BatchUpdateInstancesTransforms(0, RainTransforms, /*bWorldSpace*/ false, /*bMarkRenderStateDirty*/ true, /*bTeleport*/ true);
}

void AStormWindowActor::BeginStrike()
{
	++StrikeCount;
	bOwnThunder = false;

	// Two kinds of lightning, and most of it is the quiet kind. A discharge inside the cloud lights
	// a part of the sky from within, flickers for a third of a second and barely reaches the room.
	// A strike to ground is the one with a channel down to the trees, and it throws the window
	// across the far wall. A storm that sends one of those every few seconds is a strobe, not
	// weather.
	bGroundStrike = Random.FRand() < GroundStrikeShare;
	if (bGroundStrike)
	{
		// Return strokes: the first is the brightest, and two to four more follow down the same
		// channel.
		SubFlashesRemaining = Random.RandRange(2, 5);
		StrikeIntensity = Random.FRandRange(StrikeLux.X, StrikeLux.Y);
		bChannel = true;
	}
	else
	{
		SubFlashesRemaining = Random.RandRange(3, 8);
		StrikeIntensity = Random.FRandRange(CloudFlashLux.X, CloudFlashLux.Y);
		// One in three of them shows something: a crawler running out under the cloud base.
		bChannel = Random.FRand() < 0.34f;
	}
	bSubFlashOn = true;
	SubFlashTimer = Random.FRandRange(0.05f, 0.12f);

	// Nudge the aim so consecutive strikes throw shadows in visibly different directions.
	const FRotator Aim(Random.FRandRange(-20.f, -6.f), Random.FRandRange(108.f, 136.f), 0.f);
	LightningLight->SetRelativeRotation(Aim);

	// A strike held in the sky for a still (-StormFlash, -StormSkyFlash) stays where it was put.
	if (Forest && !bForcedStrikePlaced)
	{
		Forest->PlaceStrike(Random, bGroundStrike);
	}
	// Its thunder is AHouseSoundActor's, which counts the strikes.
}

void AStormWindowActor::StrikeNow()
{
	const float Share = GroundStrikeShare;
	GroundStrikeShare = 1.f;
	BeginStrike();
	GroundStrikeShare = Share;
	bOwnThunder = true;
	SubFlashesRemaining = 6;
	StrikeIntensity = StrikeLux.Y * 0.8f;
}

void AStormWindowActor::StageStrike(float Yaw, float Elevation, float Lux)
{
	StrikeNow();
	StrikeIntensity = Lux;
	// Across the east front and the south sides, which the film looks at.
	LightningLight->SetWorldRotation(FRotator(-30.f, 203.f, 0.f));
	if (Forest)
	{
		Forest->PlaceStrike(Random, /*bGroundStrike*/ true, Yaw, Elevation);
	}
}

void AStormWindowActor::TickLightning(float DeltaTime)
{
	if (Lead)
	{
		// Same sky, same instant: the flash is read from the lead, not rolled.
		FlashAlpha = Lead->GetFlashAlpha();
		StrikeIntensity = Lead->GetStrikeIntensity();
		const float GlowScale = (bViewUnderground || bViewSealed || bViewOutside) ? 0.f : (Setup.bOwnView ? 900.f : 260.f) * Setup.GlowScale;
		LightningGlow->SetIntensity(FlashAlpha * StrikeIntensity * GlowScale);
		SetPortal(bViewOutside ? 0.f : SkyPortalCandelas * Setup.PortalScale * (1.f + LitFlash() * PortalFlood()));
		if (Setup.bOwnView)
		{
			FollowOwnView();
		}
		return;
	}

	if (SubFlashesRemaining > 0)
	{
		SubFlashTimer -= DeltaTime;
		if (SubFlashTimer <= 0.f)
		{
			if (bSubFlashOn)
			{
				// Gap between afterbeats.
				bSubFlashOn = false;
				SubFlashTimer = Random.FRandRange(0.04f, 0.14f);
				--SubFlashesRemaining;
				if (SubFlashesRemaining <= 0)
				{
					// Now and then a second discharge follows the first within a couple of seconds;
					// otherwise the sky is left alone for a good while.
					const bool bAgain = Random.FRand() < 0.16f;
					const float Soon = Random.FRandRange(1.1f, 2.6f);
					const float Later = Random.FRandRange(StrikeInterval.X, StrikeInterval.Y);
					TimeUntilNextStrike = bAgain ? Soon : Later;
				}
			}
			else
			{
				bSubFlashOn = true;
				SubFlashTimer = Random.FRandRange(0.03f, 0.1f);
				// Return strokes fall off; a flicker in the cloud goes up as well as down.
				StrikeIntensity *= bGroundStrike ? Random.FRandRange(0.45f, 0.8f) : Random.FRandRange(0.6f, 1.25f);
			}
		}
	}
	else
	{
		TimeUntilNextStrike -= DeltaTime;
		if (TimeUntilNextStrike <= 0.f)
		{
			BeginStrike();
		}
	}

	// Snaps on instantly but decays over a few frames, so the room dims back down instead of
	// cutting to black and the flash leaves an afterimage.
	const float Target = (SubFlashesRemaining > 0 && bSubFlashOn) ? 1.f : 0.f;
	FlashAlpha = (Target > FlashAlpha) ? Target : FMath::FInterpTo(FlashAlpha, Target, DeltaTime, 14.f);
	bool bDischarging = SubFlashesRemaining > 0 && bSubFlashOn;

	// -StormFlash: the sky held at full flash, so where a strike's light reaches can be checked in a
	// -RoomShot (a strike cannot be timed into a still). -StormFlashYaw=<degrees> says where in the
	// sky the strike stands (world yaw; 0 is out of the bedroom window), so it can be put in front
	// of whichever window the shot is taken through. Without the flag nothing changes.
	static const bool bForceFlash = FParse::Param(FCommandLine::Get(), TEXT("StormFlash"));
	if (bForceFlash)
	{
		FlashAlpha = 1.f;
		StrikeIntensity = StrikeLux.Y;
		bDischarging = true;
		bChannel = true;
		if (!bForcedStrikePlaced && Forest)
		{
			bForcedStrikePlaced = true;
			float Yaw = 0.f;
			FParse::Value(FCommandLine::Get(), TEXT("-StormFlashYaw="), Yaw);
			FRandomStream Fixed(1104);
			Forest->PlaceStrike(Fixed, /*bGroundStrike*/ true, Yaw);
		}
	}

	// Never drops to zero: the floor value is the overcast sky the storm sits under, and it is what
	// keeps the window a faint blue rectangle between strikes.
	LightningLight->SetIntensity(StormAmbientLux + LitFlash() * StrikeIntensity);
	// From outside it is a lamp a metre in front of the wall, and burns a white hole in it.
	LightningGlow->SetIntensity((bViewUnderground || bViewSealed || bViewOutside) ? 0.f : FlashAlpha * StrikeIntensity * 260.f);
	// The window itself floods when the sky goes off: from inside a room, that — not the bolt — is
	// what a strike actually looks like.
	SetPortal(bViewOutside ? 0.f : SkyPortalCandelas * (1.f + LitFlash() * PortalFlood()));

	// The sky: the cloud round the strike lit from inside for as long as the flash lasts, and the
	// channel only while it is actually discharging. It snaps off with the sub-flash rather than
	// fading, which is what stops it looking like a hanging neon tube.
	if (Forest)
	{
		// -StormSkyFlash: the strike held in the sky only, at -StormFlashYaw, with the room's lights
		// left as they are between strikes. -StormFlash whites the room out; this is for looking at
		// the bolt and the lit cloud through a window in a still.
		static const bool bSkyOnly = FParse::Param(FCommandLine::Get(), TEXT("StormSkyFlash"));
		if (bSkyOnly && !bForcedStrikePlaced)
		{
			bForcedStrikePlaced = true;
			float Yaw = 0.f;
			FParse::Value(FCommandLine::Get(), TEXT("-StormFlashYaw="), Yaw);
			FRandomStream Fixed(1104);
			Forest->PlaceStrike(Fixed, /*bGroundStrike*/ true, Yaw);
		}
		const float Strength = FMath::Clamp(StrikeIntensity / StrikeLux.Y, 0.f, 1.f);
		Forest->UpdateStorm(bSkyOnly ? 1.f : FlashAlpha * FMath::Lerp(0.3f, 1.f, Strength), bSkyOnly || (bDischarging && bChannel), GetWindGust());
	}
}

float AStormWindowActor::PortalFlood() const
{
	// How many times over the sky in the opening brightens at the top of a flash: tenfold for the
	// strongest strike to ground, and in proportion for a flicker in the cloud, which is a pulse
	// in the window's light and no more.
	return 9.f * FMath::Clamp(StrikeIntensity / StrikeLux.Y, 0.f, 1.f);
}

void AStormWindowActor::FollowOwnView()
{
	// Same strike as the lead, seen out of a different side of the house: the flash thrown from a
	// new place, once per strike. The strike itself is in the one sky (AStormForestActor), and from
	// this side it may be no more than the cloud lighting up.
	const int32 LeadStrike = Lead->GetStrikeCount();
	if (LeadStrike != FollowedStrike)
	{
		FollowedStrike = LeadStrike;
		LightningGlow->SetRelativeLocation(FVector(Random.FRandRange(1600.f, 2400.f), Random.FRandRange(-900.f, 900.f),
			(Setup.SillHeight + Setup.TopHeight) * 0.5f + Random.FRandRange(450.f, 1000.f)));
	}
}

void AStormWindowActor::SetPortal(float Candelas)
{
	const float Lit = Candelas * PortalFade;
	SkyPortal->SetIntensity(Lit);
	if (SkyPortal->IsVisible() != (Lit > 0.f))
	{
		SkyPortal->SetVisibility(Lit > 0.f);
	}
}

void AStormWindowActor::ChoosePortals(float DeltaTime)
{
	PortalChoiceIn -= DeltaTime;
	if (PortalChoiceIn > 0.f)
	{
		return;
	}
	PortalChoiceIn = 0.1f;
	// -AllPortals: as it was, for comparing.
	static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("AllPortals"));
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (bAll || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	if (RoomBoxes.IsEmpty())
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			// The cellar is known by SetViewUnderground: its box would take in the ground floor's boards.
			const EStormRoom Room = StormRoomOf(*It);
			if (Room != EStormRoom::Unknown && Room != EStormRoom::Cellar)
			{
				RoomBoxes.Emplace(static_cast<uint8>(Room), It->GetComponentsBoundingBox(/*bNonColliding*/ true));
				UE_LOG(LogTemp, Log, TEXT("Storm: %s is %s"), *It->GetClass()->GetName(), *RoomBoxes.Last().Value.ToString());
			}
		}
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	EStormRoom From = bViewUnderground ? EStormRoom::Cellar : EStormRoom::Unknown;
	if (!bViewUnderground)
	{
		// Walls are shared and some boxes reach past their room: the smallest that holds him.
		double Smallest = TNumericLimits<double>::Max();
		for (const TPair<uint8, FBox>& Room : RoomBoxes)
		{
			if (Room.Value.IsInside(Eye) && Room.Value.GetVolume() < Smallest)
			{
				Smallest = Room.Value.GetVolume();
				From = static_cast<EStormRoom>(Room.Key);
			}
		}
	}
	int32 On = 0;
	for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
	{
		It->bPortalWanted = StormLightReaches(From, StormRoomOf(It->GetOwner()), Eye.Z);
		On += It->bPortalWanted;
	}
	static int32 LastFrom = -1;
	if (LastFrom != static_cast<int32>(From))
	{
		LastFrom = static_cast<int32>(From);
		UE_LOG(LogTemp, Log, TEXT("Storm: the eye is in room %d, %d windows lit"), LastFrom, On);
	}
}

void AStormWindowActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ElapsedTime += DeltaTime;

	if (!Lead)
	{
		ChoosePortals(DeltaTime);
	}
	PortalFade = FMath::FInterpConstantTo(PortalFade, bPortalWanted ? 1.f : 0.f, DeltaTime, 4.f);
	TickLightning(DeltaTime);
	TickCurtains(DeltaTime);
	TickRain(DeltaTime);
}
