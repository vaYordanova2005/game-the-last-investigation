#include "HorrorStirComponent.h"
#include "GameFramework/Actor.h"

UHorrorStirComponent::UHorrorStirComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

UHorrorStirComponent* UHorrorStirComponent::Add(AActor* Owner, FHorrorStir&& InStir)
{
	UHorrorStirComponent* Component = NewObject<UHorrorStirComponent>(Owner);
	Component->Stir = MoveTemp(InStir);
	Component->RegisterComponent();
	Owner->AddInstanceComponent(Component);
	return Component;
}

bool UHorrorStirComponent::Start(const FVector& Feet)
{
	if (bStarted || (Stir.Prepare && !Stir.Prepare(Feet)))
	{
		return false;
	}
	bStarted = true;
	if (Stir.Move)
	{
		SetComponentTickEnabled(true);
	}
	return true;
}

void UHorrorStirComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Time += DeltaTime;
	const float A = FMath::Min(Time / Stir.Seconds, 1.f);
	Stir.Move(A);
	if (A >= 1.f)
	{
		SetComponentTickEnabled(false);
	}
}
