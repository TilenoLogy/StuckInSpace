// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ElectricityMachineBase.h"
#include "InteractableInterface.h"
#include "CoalGenerator.generated.h"

/**
 * 
 */
UCLASS()
class STUCKINSPACE_API ACoalGenerator : public AElectricityMachineBase, public IInteractableInterface
{
	GENERATED_BODY()

public:
	ACoalGenerator();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void Interact_Implementation() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Electricity")
	float PowerProductionWhenFueled = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fuel", meta = (ClampMin = "0.0"))
	float EnergyPerCoal = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fuel")
	float RemainingFuelEnergy = 0.f;
};
