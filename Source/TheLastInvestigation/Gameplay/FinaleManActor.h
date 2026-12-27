#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FinaleManActor.generated.h"

class UPoseableMeshComponent;

/**
 * The man the finale follows (Tools/make_finale_man.py): a skinned body with no animation of its own.
 * Every frame he is given one FPose, and his skeleton is worked out from it: the pelvis is put where it
 * says, the legs reach for the two feet, the arms hang and swing or reach for a grip. The feet are given
 * in the world, so a foot that is down stays exactly where it stands.
 *
 * In his own space he faces +Y, his left is +X, and the origin is on the floor under him.
 */
UCLASS()
class AFinaleManActor : public AActor
{
	GENERATED_BODY()

public:
	AFinaleManActor();

	struct FFoot
	{
		/** Where the sole's middle under the ankle is, in the world. */
		FVector At = FVector::ZeroVector;
		float Yaw = 0.f;
		/** Degrees the heel is off the floor about the ball of the foot; negative, the toes are up. */
		float Heel = 0.f;
	};
	struct FPose
	{
		/** The floor under him and the way he faces. */
		FVector At = FVector::ZeroVector;
		float Yaw = 0.f;
		/** The hips over At, and off it: to his left, forward. */
		float HipHeight = 98.f;
		FVector2D HipShift = FVector2D::ZeroVector;
		/** Degrees: the trunk forward, the hips turned to his left, the shoulders against them. */
		float Lean = 3.f;
		float HipTurn = 0.f;
		float ChestTurn = 0.f;
		/** The head against the trunk: down is positive, to his left is positive. */
		float HeadDown = 0.f;
		float HeadLeft = 0.f;
		FFoot Left;
		FFoot Right;
		/** Each arm's swing forward from hanging, and the bend at the elbow, in degrees. */
		float SwingLeft = 0.f;
		float SwingRight = 0.f;
		float BendLeft = 18.f;
		float BendRight = 18.f;
		/** How far each hand has left that swing for its grip (0..1), and the grips, in the world. */
		float GripLeft = 0.f;
		float GripRight = 0.f;
		FVector GripLeftAt = FVector::ZeroVector;
		FVector GripRightAt = FVector::ZeroVector;
		/** The left fist closed on something. */
		float Fist = 0.f;
		/** 0, the hand turned for something over or in front of him; 1, hanging at his side with a weight in it. */
		float Carry = 0.f;
		/** Which way the knuckles lie, index to little finger, in degrees from straight ahead round by the outside: 0 ahead, 90 out (palm down), 180 behind. */
		float Knuckles = 90.f;
	};
	/** Where a wire held in the left fist lies, in the world, and the yaw it runs along. */
	FVector GetHeldAt() const { return HeldAt; }
	float GetHeldYaw() const { return HeldAlong.Rotation().Yaw; }
	void SetPose(const FPose& Pose);
	bool IsReady() const { return Bones.Num() > 0; }

	/** The middle of the seat of his trousers under the hip joints' height when he sits. */
	static constexpr float LegReach = 93.f;

protected:
	virtual void PostInitializeComponents() override;

private:
	struct FBone
	{
		int32 Parent = INDEX_NONE;
		FTransform RefLocal;
		FTransform RefSpace;
		FTransform Local;
		FTransform Space;
	};
	int32 Find(const TCHAR* Name) const;
	void Refresh(int32 From);
	/** Turns a bone, and all that hangs from it, by Turn about its own head. */
	void Turn(int32 Bone, const FQuat& By);
	/** Turns a bone so that Child lies along Direction. */
	void Aim(int32 Bone, int32 Child, const FVector& Direction);
	/** Upper and Lower reach with End for Target, the joint between them bent towards Pole. */
	void Reach(int32 Upper, int32 Lower, int32 End, const FVector& Target, const FVector& Pole);
	void PlaceFoot(const TCHAR* Side, const FFoot& Foot, const FTransform& World);
	void PlaceArm(const TCHAR* Side, float Out, float Swing, float Bend, float Grip, const FVector& GripAt, float Fist, float Carry, float KnuckleTurn, const FQuat& Chest);

	FVector HeldAt = FVector::ZeroVector;
	FVector HeldAlong = FVector::ForwardVector;

	UPROPERTY(VisibleAnywhere, Category = "Man")
	TObjectPtr<UPoseableMeshComponent> Body;

	TArray<FBone> Bones;
	TMap<FString, int32> Index;
};
