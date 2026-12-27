#include "FinaleManActor.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"

namespace
{
	const FVector ManLeft(1.f, 0.f, 0.f);
	const FVector ManForward(0.f, 1.f, 0.f);

	/** Degrees forward about his left-right axis: what is over the axis goes forward, what hangs goes back. */
	FQuat ManPitch(float Degrees)
	{
		return FQuat(ManLeft, FMath::DegreesToRadians(-Degrees));
	}
	/** Degrees to his left about the vertical. */
	FQuat ManTurn(float Degrees)
	{
		return FQuat(FVector::UpVector, FMath::DegreesToRadians(-Degrees));
	}
}

AFinaleManActor::AFinaleManActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetBoundsScale(2.f);
	Body->SetReceivesDecals(false);
}

void AFinaleManActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Meshes/finale_man.finale_man"));
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("Finale: no man (Tools/make_finale_man.py, then build_art.py -ArtStage=man)"));
		return;
	}
	Body->SetSkinnedAssetAndUpdate(Mesh);
	// As on the man on the hook: the colours MakeHuman ships taken down a little into the room.
	const TPair<const TCHAR*, FLinearColor> Tints[] = {
		{ TEXT("Suit"), FLinearColor(0.45f, 0.45f, 0.47f) }, { TEXT("Skin"), FLinearColor(0.50f, 0.47f, 0.45f) },
		{ TEXT("Hair"), FLinearColor(0.50f, 0.48f, 0.46f) }, { TEXT("Shoes"), FLinearColor(0.30f, 0.30f, 0.30f) } };
	for (const TPair<const TCHAR*, FLinearColor>& Tint : Tints)
	{
		const int32 Slot = Body->GetMaterialIndex(FName(Tint.Key));
		if (Slot != INDEX_NONE)
		{
			UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Body->GetMaterial(Slot), this);
			Mat->SetVectorParameterValue(TEXT("Tint"), Tint.Value);
			if (FCString::Strcmp(Tint.Key, TEXT("Suit")) == 0)
			{
				// Wool: at the neutral 0.55 the lamps made leather of it.
				Mat->SetScalarParameterValue(TEXT("RoughnessScale"), 1.7f);
			}
			Body->SetMaterial(Slot, Mat);
		}
	}

	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	for (int32 i = 0; i < Skeleton.GetNum(); ++i)
	{
		FBone& Bone = Bones.AddDefaulted_GetRef();
		Bone.Parent = Skeleton.GetParentIndex(i);
		Bone.RefLocal = Skeleton.GetRefBonePose()[i];
		Bone.RefSpace = Bone.Parent == INDEX_NONE ? Bone.RefLocal : Bone.RefLocal * Bones[Bone.Parent].RefSpace;
		Index.Add(Skeleton.GetBoneName(i).ToString().ToLower(), i);
	}
	const FVector Hip = Bones[Find(TEXT("thigh_l"))].RefSpace.GetLocation();
	const FVector Toe = Bones[Find(TEXT("ball_l"))].RefSpace.GetLocation();
	const FVector Top = Bones[Find(TEXT("head"))].RefSpace.GetLocation();
	UE_LOG(LogTemp, Log, TEXT("Finale: the man has %d bones, left hip %s, left toe %s, head %s, root scale %s"),
		Bones.Num(), *Hip.ToCompactString(), *Toe.ToCompactString(), *Top.ToCompactString(), *Bones[0].RefSpace.GetScale3D().ToCompactString());
}

int32 AFinaleManActor::Find(const TCHAR* Name) const
{
	const int32* At = Index.Find(Name);
	checkf(At, TEXT("The finale's man has no bone %s"), Name);
	return *At;
}

void AFinaleManActor::Refresh(int32 From)
{
	for (int32 i = From; i < Bones.Num(); ++i)
	{
		Bones[i].Space = Bones[i].Parent == INDEX_NONE ? Bones[i].Local : Bones[i].Local * Bones[Bones[i].Parent].Space;
	}
}

void AFinaleManActor::Turn(int32 Bone, const FQuat& By)
{
	FTransform Space = Bones[Bone].Space;
	Space.SetRotation((By * Space.GetRotation()).GetNormalized());
	Bones[Bone].Local = Bones[Bone].Parent == INDEX_NONE ? Space : Space.GetRelativeTransform(Bones[Bones[Bone].Parent].Space);
	Refresh(Bone);
}

void AFinaleManActor::Aim(int32 Bone, int32 Child, const FVector& Direction)
{
	const FVector Now = Bones[Child].Space.GetLocation() - Bones[Bone].Space.GetLocation();
	Turn(Bone, FQuat::FindBetweenVectors(Now, Direction));
}

void AFinaleManActor::Reach(int32 Upper, int32 Lower, int32 End, const FVector& Target, const FVector& Pole)
{
	const FVector From = Bones[Upper].Space.GetLocation();
	const float A = FVector::Dist(From, Bones[Lower].Space.GetLocation());
	const float B = FVector::Dist(Bones[Lower].Space.GetLocation(), Bones[End].Space.GetLocation());
	const FVector Way = (Target - From).GetSafeNormal();
	const float Far = FMath::Clamp(static_cast<float>(FVector::Dist(From, Target)), FMath::Abs(A - B) + 1.f, (A + B) * 0.997f);
	const FVector Side = (Pole - Way * FVector::DotProduct(Pole, Way)).GetSafeNormal();
	const float Along = (A * A - B * B + Far * Far) / (2.f * Far);
	const float Off = FMath::Sqrt(FMath::Max(A * A - Along * Along, 0.f));
	const FVector Joint = From + Way * Along + Side * Off;
	Aim(Upper, Lower, Joint - From);
	Aim(Lower, End, From + Way * Far - Joint);
}

void AFinaleManActor::PlaceFoot(const TCHAR* Side, const FFoot& Foot, const FTransform& World)
{
	const auto Bone = [this, Side](const TCHAR* Name) { return Find(*FString::Printf(TEXT("%s_%s"), Name, Side)); };
	const int32 Thigh = Bone(TEXT("thigh"));
	const int32 Calf = Bone(TEXT("calf"));
	const int32 Ankle = Bone(TEXT("foot"));
	const int32 Ball = Bone(TEXT("ball"));

	const FVector Sole = World.InverseTransformPosition(Foot.At);
	const FQuat Yaw = ManTurn(-(Foot.Yaw - (World.Rotator().Yaw + 90.f)));
	// The rest pose stands with its feet a little out; the foot's own forward is where its ball is.
	const FVector AnkleRef = Bones[Ankle].RefSpace.GetLocation();
	const FVector BallRef = Bones[Ball].RefSpace.GetLocation();
	const FVector ToBall(0.f, FVector::Dist2D(AnkleRef, BallRef), BallRef.Z - AnkleRef.Z);
	// The heel comes up about the ball; the toes come up about the heel, which is under the ankle.
	FVector AnkleAt(0.f, 0.f, AnkleRef.Z);
	const FQuat Tip = ManPitch(Foot.Heel);
	if (Foot.Heel > 0.f)
	{
		const FVector Pivot(0.f, ToBall.Y, 2.f);
		AnkleAt = Pivot + Tip.RotateVector(AnkleAt - Pivot);
	}
	else
	{
		const FVector Pivot(0.f, -4.f, 0.f);
		AnkleAt = Pivot + Tip.RotateVector(AnkleAt - Pivot);
	}
	AnkleAt = Sole + Yaw.RotateVector(AnkleAt);

	const FVector KneeWay = Yaw.RotateVector(ManForward) + ManForward * 0.6f;
	Reach(Thigh, Calf, Ankle, AnkleAt, KneeWay);
	// The foot flat and straight ahead, tipped, and turned the way it stands.
	const FQuat Straight = FQuat::FindBetweenVectors(FVector(BallRef.X - AnkleRef.X, BallRef.Y - AnkleRef.Y, 0.f), ManForward);
	const FQuat Wanted = Yaw * Tip * Straight * Bones[Ankle].RefSpace.GetRotation();
	Turn(Ankle, Wanted * Bones[Ankle].Space.GetRotation().Inverse());
	if (Foot.Heel > 0.f)
	{
		// The toes stay on the floor.
		const FQuat Flat = Yaw * Straight * Bones[Ball].RefSpace.GetRotation();
		Turn(Ball, Flat * Bones[Ball].Space.GetRotation().Inverse());
	}
}

void AFinaleManActor::PlaceArm(const TCHAR* Side, float Out, float Swing, float Bend, float Grip, const FVector& GripAt, float Fist, float Carry, float KnuckleTurn, const FQuat& Chest)
{
	const auto Bone = [this, Side](const TCHAR* Name) { return Find(*FString::Printf(TEXT("%s_%s"), Name, Side)); };
	const int32 Upper = Bone(TEXT("upperarm"));
	const int32 Lower = Bone(TEXT("lowerarm"));
	const int32 Hand = Bone(TEXT("hand"));
	const int32 Middle = Bone(TEXT("middle_01"));

	const auto Hang = [](float Forward, float Sideways)
	{
		const float A = FMath::DegreesToRadians(Forward);
		return FVector(Sideways, FMath::Sin(A), -FMath::Cos(A)).GetSafeNormal();
	};
	const FVector UpperWay = Chest.RotateVector(Hang(Swing, Out * 0.13f));
	const FVector LowerWay = Chest.RotateVector(Hang(Swing + Bend, Out * 0.02f));
	Aim(Upper, Lower, UpperWay);
	Aim(Lower, Hand, LowerWay);
	Aim(Hand, Middle, (LowerWay + FVector(0.f, 0.05f, 0.f)).GetSafeNormal());

	const int32 Index1 = Bone(TEXT("index_01"));
	const int32 Pinky1 = Bone(TEXT("pinky_01"));
	const int32 Middle2 = Bone(TEXT("middle_02"));
	const int32 Middle3 = Bone(TEXT("middle_03"));
	const auto Place = [this](int32 One) { return Bones[One].Space.GetLocation(); };
	const float Curl = FMath::DegreesToRadians(FMath::Lerp(14.f, 62.f, Fist)) * -Out;
	// The middle of the curl of the fingers, where a wire held in them lies.
	const auto Held = [&]()
	{
		const FVector Tip = Place(Middle3) + FQuat((Place(Pinky1) - Place(Index1)).GetSafeNormal(), Curl).RotateVector(Place(Middle3) - Place(Middle2)) * 0.9f;
		return (Place(Middle) + Place(Middle2) + Place(Middle3) + Tip) * 0.25f;
	};

	// Hanging, a hand has its thumb ahead and its palm to the thigh.
	const auto TurnHand = [&](float Knuckle, FVector Fingers, float Weight)
	{
		const float Round = FMath::DegreesToRadians(Knuckle);
		const FVector Across = ManForward * FMath::Cos(Round) + ManLeft * Out * FMath::Sin(Round);
		Fingers = (Fingers - Across * FVector::DotProduct(Fingers, Across)).GetSafeNormal();
		const FQuat Now = FRotationMatrix::MakeFromXY(Place(Middle) - Place(Hand), Place(Pinky1) - Place(Index1)).ToQuat();
		const FQuat Wanted = FRotationMatrix::MakeFromXY(Fingers, Across).ToQuat();
		Turn(Hand, FQuat::Slerp(FQuat::Identity, Wanted * Now.Inverse(), Weight));
	};
	TurnHand(155.f, LowerWay, 1.f);
	if (Grip > 0.f)
	{
		// The hand is turned so that its knuckles lie along what it holds, and its fingers on from the arm.
		const FVector Shoulder = Place(Upper);
		const FVector Elbow = Shoulder + FVector(Out * 8.f, -4.f, -26.f);
		TurnHand(KnuckleTurn, FMath::Lerp((GripAt - Elbow).GetSafeNormal(), -FVector::UpVector, Carry), Grip);
	}

	// The fingers: loosely bent, or shut. Each joint turns about the line across the knuckles.
	const FVector Knuckles = (Place(Pinky1) - Place(Index1)).GetSafeNormal();
	for (const TCHAR* Finger : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
	{
		for (int32 Joint = 1; Joint <= 3; ++Joint)
		{
			Turn(Find(*FString::Printf(TEXT("%s_%02d_%s"), Finger, Joint, Side)), FQuat(Knuckles, Curl));
		}
	}
	if (Fist > 0.f)
	{
		// The thumb over them.
		const int32 Thumb1 = Bone(TEXT("thumb_01"));
		const int32 Thumb2 = Bone(TEXT("thumb_02"));
		const int32 Thumb3 = Bone(TEXT("thumb_03"));
		const FVector Over = Place(Middle2);
		Aim(Thumb1, Thumb2, FMath::Lerp((Place(Thumb2) - Place(Thumb1)).GetSafeNormal(), (Over - Place(Thumb1)).GetSafeNormal(), Fist * 0.45f));
		Aim(Thumb2, Thumb3, FMath::Lerp((Place(Thumb3) - Place(Thumb2)).GetSafeNormal(), (Over - Place(Thumb2)).GetSafeNormal(), Fist * 0.8f));
	}

	{
		// The arm then brings the wrist to where that hand holds the thing (or hangs), the hand kept as it is turned.
		const FQuat Kept = Bones[Hand].Space.GetRotation();
		const FVector From = Held() - Place(Hand);
		// Up to a thing over him the hand goes in a bow, out before him, not up along his chest.
		const float Rise = FMath::Max(0.f, static_cast<float>(GripAt.Z - Held().Z));
		const FVector To = FMath::Lerp(Held(), GripAt, Grip) + ManForward * (Rise * 0.6f * Grip * (1.f - Grip));
		const FVector Wrist = To - From;
		// The elbow is behind a hand that is low, and under one that is up.
		const float Raised = FMath::SmoothStep(-45.f, 5.f, static_cast<float>(Wrist.Z - Place(Upper).Z));
		const FVector Pole = FMath::Lerp(FVector(Out * 0.25f, -1.f, -0.2f), FVector(Out * 0.42f, -0.15f, -0.9f), Raised);
		// The arm is laid out again from the rest pose each time: turned on from where it hangs, it
		// arrives wrung about its own length, and the shoulder of the coat with it.
		const auto Lay = [&]()
		{
			Bones[Upper].Local = Bones[Upper].RefLocal;
			Bones[Lower].Local = Bones[Lower].RefLocal;
			Refresh(Upper);
			Reach(Upper, Lower, Hand, Wrist, Pole);
		};
		Lay();
		// A raised arm takes its shoulder up and forward with it.
		const FVector Arm = (Place(Lower) - Place(Upper)).GetSafeNormal();
		const float Lift = FMath::SmoothStep(-0.75f, 0.5f, static_cast<float>(Arm.Z)) * Grip;
		const float Ahead = FMath::Clamp(static_cast<float>(Arm.Y), 0.f, 1.f) * Grip;
		Turn(Bone(TEXT("clavicle")), FQuat(ManForward, FMath::DegreesToRadians(-26.f * Lift * Out)) * FQuat(FVector::UpVector, FMath::DegreesToRadians(12.f * Ahead * Out)));
		Lay();
		// Turned over, a hand turns its whole forearm with it; left to the wrist alone it is wrung.
		const FVector Bone1 = (Place(Hand) - Place(Lower)).GetSafeNormal();
		const FQuat Unturned = Bones[Lower].Space.GetRotation() * Bones[Hand].RefLocal.GetRotation();
		const float Wrung = FMath::UnwindRadians((Kept * Unturned.Inverse()).GetTwistAngle(Bone1));
		Turn(Upper, FQuat((Place(Lower) - Place(Upper)).GetSafeNormal(), Wrung * 0.2f));
		Reach(Upper, Lower, Hand, Wrist, Pole);
		Turn(Lower, FQuat((Place(Hand) - Place(Lower)).GetSafeNormal(), Wrung * 0.6f));
		Turn(Hand, Kept * Bones[Hand].Space.GetRotation().Inverse());
	}
	if (Out > 0.f)
	{
		HeldAt = Held();
		HeldAlong = Knuckles;
	}
}

void AFinaleManActor::SetPose(const FPose& Pose)
{
	if (!IsReady())
	{
		return;
	}
	const FTransform World(FRotator(0.f, Pose.Yaw - 90.f, 0.f), Pose.At);
	SetActorTransform(World);
	for (FBone& Bone : Bones)
	{
		Bone.Local = Bone.RefLocal;
	}
	Refresh(0);

	const int32 Pelvis = Find(TEXT("pelvis"));
	const FVector HipRef = (Bones[Find(TEXT("thigh_l"))].RefSpace.GetLocation() + Bones[Find(TEXT("thigh_r"))].RefSpace.GetLocation()) * 0.5f;
	Turn(Pelvis, ManTurn(Pose.HipTurn) * ManPitch(Pose.Lean * 0.35f));
	// Turned about its own head; put back so that the hips' middle is where it is asked for.
	const FVector HipNow = (Bones[Find(TEXT("thigh_l"))].Space.GetLocation() + Bones[Find(TEXT("thigh_r"))].Space.GetLocation()) * 0.5f;
	FTransform At = Bones[Pelvis].Space;
	At.AddToTranslation(FVector(Pose.HipShift.X, Pose.HipShift.Y + HipRef.Y * 0.f, Pose.HipHeight) - HipNow);
	Bones[Pelvis].Local = Bones[Pelvis].Parent == INDEX_NONE ? At : At.GetRelativeTransform(Bones[Bones[Pelvis].Parent].Space);
	Refresh(Pelvis);

	// The trunk: the rest of the lean and the shoulders' turn, shared up the spine.
	for (const TCHAR* Joint : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") })
	{
		Turn(Find(Joint), ManTurn((Pose.ChestTurn - Pose.HipTurn) / 3.f) * ManPitch(Pose.Lean * 0.65f / 3.f));
	}
	const FQuat Heading = ManTurn(Pose.ChestTurn);
	const FQuat Level = ManTurn(Pose.HeadLeft - Pose.ChestTurn * 0.8f);
	// The neck takes some of it, the head the rest; and he holds his head up against his own lean.
	Turn(Find(TEXT("neck_01")), FQuat::Slerp(FQuat::Identity, Level, 0.4f) * ManPitch(Pose.HeadDown * 0.45f - Pose.Lean * 0.4f));
	Turn(Find(TEXT("head")), FQuat::Slerp(FQuat::Identity, Level, 0.6f) * ManPitch(Pose.HeadDown * 0.55f - Pose.Lean * 0.4f));

	PlaceFoot(TEXT("l"), Pose.Left, World);
	PlaceFoot(TEXT("r"), Pose.Right, World);
	PlaceArm(TEXT("l"), 1.f, Pose.SwingLeft, Pose.BendLeft, Pose.GripLeft, World.InverseTransformPosition(Pose.GripLeftAt), Pose.Fist, Pose.Carry, Pose.Knuckles, Heading);
	PlaceArm(TEXT("r"), -1.f, Pose.SwingRight, Pose.BendRight, Pose.GripRight, World.InverseTransformPosition(Pose.GripRightAt), 0.f, 0.f, 90.f, Heading);
	HeldAt = World.TransformPosition(HeldAt);
	HeldAlong = World.TransformVectorNoScale(HeldAlong);

	if (Body->BoneSpaceTransforms.Num() == Bones.Num())
	{
		for (int32 i = 0; i < Bones.Num(); ++i)
		{
			Body->BoneSpaceTransforms[i] = Bones[i].Local;
		}
		Body->MarkRefreshTransformDirty();
	}
}
