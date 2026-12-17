// Fill out your copyright notice in the Description page of Project Settings.


#include "CoalGenerator.h"
#include "MyCharacter.h"
#include "NetworkManager.h"
#include "Kismet/GameplayStatics.h"

ACoalGenerator::ACoalGenerator()
{
	PowerProduction = 0.f;
}

void ACoalGenerator::BeginPlay()
{
	Super::BeginPlay();

	RemainingFuelEnergy = 0.f;
	PowerProduction = 0.f;
}

void ACoalGenerator::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (RemainingFuelEnergy <= 0.f || PowerProduction <= 0.f || DeltaTime <= 0.f)
	{
		return;
	}

	RemainingFuelEnergy = FMath::Max(0.f, RemainingFuelEnergy - PowerProduction * DeltaTime);
	if (RemainingFuelEnergy <= 0.f)
	{
		PowerProduction = 0.f;

		if (IsValid(PowerNetwork))
		{
			PowerNetwork->RecalculateNetwork();
		}
	}
}

void ACoalGenerator::Interact_Implementation()
{
	if (RemainingFuelEnergy > 0.f || EnergyPerCoal <= 0.f || PowerProductionWhenFueled <= 0.f)
	{
		return;
	}

	AMyCharacter* Character = Cast<AMyCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Character || !Character->FindItem(1, TEXT("Coal_Chunk")) ||
		!Character->UseItem(TEXT("Coal_Chunk"), 1))
	{
		return;
	}

	RemainingFuelEnergy += EnergyPerCoal;
	PowerProduction = PowerProductionWhenFueled;

	if (IsValid(PowerNetwork))
	{
		PowerNetwork->RecalculateNetwork();
	}
}

