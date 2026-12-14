// Fill out your copyright notice in the Description page of Project Settings.


#include "AutoMinersBase.h"
#include "MyCharacter.h"
#include "OreSpawnOutside.h"
#include "BatteryBase.h"
#include "NetworkManager.h"
#include "Components/StaticMeshComponent.h"

// Sets default values
AAutoMinersBase::AAutoMinersBase()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	
	DestroyedItemID = FName(TEXT("Miner"));

}

// Called when the game starts or when spawned
void AAutoMinersBase::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void AAutoMinersBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bNeedsGroundSnap)
	{
		bNeedsGroundSnap = false;
		AMyCharacter::SnapActorToGround(this);
	}
}

void AAutoMinersBase::Damage_Implementation()
{
	if (SpawnPoint)
	{
		SpawnPoint->EnableOreSpawning();
		SpawnPoint->SpawnCall();
	}

	Super::Damage_Implementation();

}


void AAutoMinersBase::StartMining()
{
	if (IsMining)
	{
		return;
	}

	IsMining = true;
	GetWorldTimerManager().SetTimer(
		MinerTimer,
		this,
		&AAutoMinersBase::MineOre,
		MiningInterval,
		true
	);

}

void AAutoMinersBase::StopMining()
{
	IsMining = false;
	GetWorldTimerManager().ClearTimer(MinerTimer);
}

void AAutoMinersBase::MineOre()
{
	if (StoredAmount >= StorageCapacity)
	{
		return;
	}

	if (!ConsumeElectricity())
	{
		return;
	}

	StoredAmount++;
}

bool AAutoMinersBase::HasEnoughElectricity() const
{
	if (ElectricityCost <= 0.f)
	{
		return true;
	}

	if (!IsValid(PowerNetwork))
	{
		return false;
	}

	float AvailableEnergy = 0.f;
	for (AElectricityMachineBase* Device : PowerNetwork->Devices)
	{
		if (!IsValid(Device))
		{
			continue;
		}

		if (const ABatteryBase* Battery = Cast<ABatteryBase>(Device))
		{
			AvailableEnergy += Battery->AmountOfEnergy;
		}
	}

	return AvailableEnergy >= ElectricityCost;
}

bool AAutoMinersBase::ConsumeElectricity()
{
	
	if (!HasEnoughElectricity())
	{
		return false;
	}

	if (ElectricityCost <= 0.f)
	{
		return true;
	}

	float RemainingCost = ElectricityCost;
	for (AElectricityMachineBase* Device : PowerNetwork->Devices)
	{
		if (RemainingCost <= 0.f)
		{
			break;
		}

		if (ABatteryBase* Battery = Cast<ABatteryBase>(Device))
		{
			RemainingCost -= Battery->RemoveEnergy(RemainingCost);
		}
	}

	return RemainingCost <= 0.f;
}


void AAutoMinersBase::CollectOre(AMyCharacter* Character)
{
	
	if (!Character || StoredAmount <= 0)
	{
		return;
	}

	if (OreItemID.IsNone())
	{
		return;
	}

	Character->AddItem(OreItemID, StoredAmount);

	StoredAmount = 0;
}