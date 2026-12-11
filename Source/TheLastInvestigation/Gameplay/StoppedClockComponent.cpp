#include "StoppedClockComponent.h"

namespace
{
	TArray<TWeakObjectPtr<UStoppedClockComponent>>& StoppedClockRegistry()
	{
		static TArray<TWeakObjectPtr<UStoppedClockComponent>> Clocks;
		return Clocks;
	}
}

UStoppedClockComponent* UStoppedClockComponent::AddTo(USceneComponent* Parent, const FVector& Location, const FRotator& Rotation, float InDialRadius)
{
	if (!Parent || !Parent->GetOwner())
	{
		return nullptr;
	}
	UStoppedClockComponent* Clock = NewObject<UStoppedClockComponent>(Parent->GetOwner());
	Clock->DialRadius = InDialRadius;
	Clock->SetupAttachment(Parent);
	Clock->SetRelativeLocationAndRotation(Location, Rotation);
	Clock->RegisterComponent();
	// For placing -RoomShot cameras on a dial, like the keys' spawn line.
	UE_LOG(LogTemp, Log, TEXT("Stopped clock on %s at %s facing %s"), *GetNameSafe(Parent->GetOwner()),
		*Clock->GetComponentLocation().ToCompactString(), *Clock->GetForwardVector().ToCompactString());
	return Clock;
}

const TArray<TWeakObjectPtr<UStoppedClockComponent>>& UStoppedClockComponent::All()
{
	TArray<TWeakObjectPtr<UStoppedClockComponent>>& Clocks = StoppedClockRegistry();
	Clocks.RemoveAll([](const TWeakObjectPtr<UStoppedClockComponent>& Clock) { return !Clock.IsValid(); });
	return Clocks;
}

void UStoppedClockComponent::OnRegister()
{
	Super::OnRegister();
	StoppedClockRegistry().AddUnique(this);
}

void UStoppedClockComponent::OnUnregister()
{
	StoppedClockRegistry().Remove(this);
	Super::OnUnregister();
}
