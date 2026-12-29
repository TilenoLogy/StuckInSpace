// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlaceableBase.h"
#include "Components/StaticMeshComponent.h"
#include "MachineBase.generated.h"

UCLASS()
class STUCKINSPACE_API AMachineBase : public APlaceableBase
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMachineBase();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	bool bCanInteract = true;

	UPROPERTY(VisibleAnywhere)
	UStaticMeshComponent* Mesh;

};

