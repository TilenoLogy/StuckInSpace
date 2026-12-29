// Fill out your copyright notice in the Description page of Project Settings.

#include "MyCharacter.h"
#include "ItemData.h"
#include "Engine/DataTable.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"

#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputActionValue.h"

#include "GameFramework/CharacterMovementComponent.h"

#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "BreakInterface.h"
#include "InteractableInterface.h"
#include "PlaceableBase.h"
#include "MachineBase.h"
#include "ElectricityMachineBase.h"
#include "WireBase.h"
#include "EngineUtils.h"
#include "OxygenGenerator.h"
#include "OxygenTankData.h"
#include "DamageOverlayWidget.h"
#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/CapsuleComponent.h"


// Sets default values
AMyCharacter::AMyCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

}

// Called when the game starts or when spawned
void AMyCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (InteractionPromptWidgetClass)
	{
		InteractionPromptWidget = CreateWidget<UUserWidget>(GetWorld(), InteractionPromptWidgetClass);
		if (InteractionPromptWidget)
		{
			InteractionPromptWidget->AddToViewport();
			InteractionPromptWidget->SetVisibility(ESlateVisibility::Hidden);
		}
	}

	if (DamageOverlayWidgetClass)
	{
		DamageOverlayWidget = CreateWidget<UDamageOverlayWidget>(GetWorld(), DamageOverlayWidgetClass);
		if (DamageOverlayWidget)
		{
			DamageOverlayWidget->AddToViewport();
			UpdateDamageOverlay();
		}
	}

	UpdateDamageOverlay();
	
	if (APlayerController* PC =
		Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
				LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->AddMappingContext(
					DefaultMappingContext,
					0
				);
			}
		}
	}

	AddItem(FName(TEXT("Basic_Wire")), 1);
}

// Called every frame
void AMyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateInteractionPrompt();

	if (PlayerMode == EPlayerMode::Destruction)
	{
		CheckLookedAtObject();
	}
	else if (LookedAtActor)
	{
		SetMachineHighlight(LookedAtActor, false);
		LookedAtActor = nullptr;
	}

	const bool bIsMoving = GetVelocity().SizeSquared2D() > FMath::Square(1.f);

	if (bIsRunning && bIsMoving)
	{
		Stamina -= 20.f * DeltaTime;

		if (Stamina <= 0.f)
		{
			Stamina = 0.f;
			StopRunning(FInputActionValue());
		}
	}
	else
	{
		Stamina += 10.f * DeltaTime;
		Stamina = FMath::Clamp(Stamina, 0.f, MaxStamina);
	}
}

void AMyCharacter::CheckLookedAtObject()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * InteractionDistance;
	FHitResult Hit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(LookedAtObject), true, this);

	AActor* NewTarget = nullptr;
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, QueryParams))
	{
		AActor* HitActor = Hit.GetActor();
		APlaceableBase* Placeable = Cast<APlaceableBase>(HitActor);
		if (Placeable && Placeable->bCanBeBroken)
		{
			NewTarget = Placeable;
		}
	}

	if (NewTarget == LookedAtActor)
	{
		return;
	}

	if (LookedAtActor)
	{
		SetMachineHighlight(LookedAtActor, false);
	}

	LookedAtActor = NewTarget;
	if (LookedAtActor)
	{
		SetMachineHighlight(LookedAtActor, true);
	}
}

void AMyCharacter::SetMachineHighlight(AActor* Actor, bool bHighlighted)
{
	if (!Actor)
	{
		return;
	}

	TArray<UMeshComponent*> Components;
	Actor->GetComponents<UMeshComponent>(Components);

	for (UMeshComponent* Component : Components)
	{
		Component->SetRenderCustomDepth(bHighlighted);
		if (bHighlighted)
		{
			Component->SetCustomDepthStencilValue(1);
		}
	}
}

void AMyCharacter::DamageLookedAtMachine()
{
	if (PlayerMode != EPlayerMode::Destruction)
	{
		return;
	}

	CheckLookedAtObject();

	if (!IsValid(LookedAtActor) || !LookedAtActor->Implements<UBreakInterface>())
	{
		return;
	}

	if (APlaceableBase* Placeable = Cast<APlaceableBase>(LookedAtActor))
	{
		if (!Placeable->bCanBeBroken)
		{
			return;
		}

		if (!Placeable->DestroyedItemID.IsNone())
		{
			AddItem(Placeable->DestroyedItemID, 1);
		}
		else {
			UE_LOG(LogTemp, Warning, TEXT("Neznam"));
		}

		if (AElectricityMachineBase* ElectricityMachine = Cast<AElectricityMachineBase>(Placeable))
		{
			if (UWorld* World = GetWorld())
			{
				for (TActorIterator<AWireBase> It(World); It; ++It)
				{
					AWireBase* Wire = *It;
					if (IsValid(Wire) && (Wire->FirstMachine == ElectricityMachine || Wire->SecondMachine == ElectricityMachine))
					{
						AddItem(Wire->DestroyedItemID, 1);
					}
				}
			}
		}
	}

	AActor* TargetToDamage = LookedAtActor;
	SetMachineHighlight(TargetToDamage, false);
	LookedAtActor = nullptr;
	IBreakInterface::Execute_Damage(TargetToDamage);
}

void AMyCharacter::RemoveWidgetsFromViewport(
	const TArray<TSubclassOf<UUserWidget>>& WidgetClasses,
	UUserWidget* WidgetToKeep)
{
	CurrentWidget = WidgetToKeep;
	int32 RemovedWidgetCount = 0;

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("RemoveWidgetsFromViewport: keeping widget '%s' (%s)"),
		*GetNameSafe(WidgetToKeep),
		WidgetToKeep ? *GetNameSafe(WidgetToKeep->GetClass()) : TEXT("None"));

	for (const TSubclassOf<UUserWidget>& WidgetClass : WidgetClasses)
	{
		if (!WidgetClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("RemoveWidgetsFromViewport: skipped an invalid widget class."));
			continue;
		}

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("RemoveWidgetsFromViewport: checking widget class '%s'."),
			*GetNameSafe(WidgetClass));

		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, WidgetClass, false);

		for (UUserWidget* Widget : Widgets)
		{
			if (Widget && Widget != WidgetToKeep)
			{
				UE_LOG(
					LogTemp,
					Log,
					TEXT("RemoveWidgetsFromViewport: removing widget '%s' (%s)."),
					*GetNameSafe(Widget),
					*GetNameSafe(Widget->GetClass()));
				Widget->RemoveFromParent();
				++RemovedWidgetCount;
			}
		}
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("RemoveWidgetsFromViewport: removed %d widget(s)."),
		RemovedWidgetCount);
}

bool AMyCharacter::SnapActorToGround(AActor* Actor, float TraceDistance)
{
	if (!IsValid(Actor) || !Actor->GetWorld() || TraceDistance <= 0.f)
	{
		return false;
	}

	UMeshComponent* MeshComponent = nullptr;
	TArray<UMeshComponent*> MeshComponents;
	Actor->GetComponents<UMeshComponent>(MeshComponents);

	for (UMeshComponent* Candidate : MeshComponents)
	{
		if (Candidate && Candidate->IsVisible())
		{
			MeshComponent = Candidate;
			break;
		}
	}

	if (!MeshComponent)
	{
		return false;
	}

	const FBoxSphereBounds Bounds = MeshComponent->Bounds;
	const float BottomOffset =
		(Bounds.Origin - Actor->GetActorLocation()).Z - Bounds.BoxExtent.Z;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SnapActorToGround), false, Actor);
	TArray<FHitResult> GroundHits;
	const FVector TraceStart = Bounds.Origin + FVector(0.f, 0.f, Bounds.BoxExtent.Z + 100.f);
	const FVector TraceEnd = Bounds.Origin - FVector(0.f, 0.f, Bounds.BoxExtent.Z + TraceDistance);

	if (!Actor->GetWorld()->LineTraceMultiByChannel(
		GroundHits,
		TraceStart,
		TraceEnd,
		ECC_Visibility,
		QueryParams))
	{
		return false;
	}

	FHitResult GroundHit;
	bool bFoundGround = false;
	for (const FHitResult& Hit : GroundHits)
	{
		if (const AActor* HitActor = Hit.GetActor(); HitActor && HitActor->IsActorBeingDestroyed())
		{
			continue;
		}

		if (Hit.ImpactNormal.Z >= 0.7f)
		{
			GroundHit = Hit;
			bFoundGround = true;
			break;
		}
	}

	if (!bFoundGround)
	{
		return false;
	}

	FVector CorrectedLocation = Actor->GetActorLocation();
	CorrectedLocation.Z = GroundHit.ImpactPoint.Z - BottomOffset + 1.f;
	Actor->SetActorLocation(CorrectedLocation);
	return true;
}

void AMyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent =
		Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInputComponent->BindAction(
			MoveAction,
			ETriggerEvent::Triggered,
			this,
			&AMyCharacter::Move
		);

		EnhancedInputComponent->BindAction(
			LookAction,
			ETriggerEvent::Triggered,
			this,
			&AMyCharacter::Look
		);

		EnhancedInputComponent->BindAction(
			DamageAction,
			ETriggerEvent::Started,
			this,
			&AMyCharacter::DamageLookedAtMachine);


		EnhancedInputComponent->BindAction(
			JumpAction,
			ETriggerEvent::Started,
			this,
			&AMyCharacter::StartJump);

		EnhancedInputComponent->BindAction(
			JumpAction,
			ETriggerEvent::Completed,
			this,
			&AMyCharacter::StopJump);

		EnhancedInputComponent->BindAction(
			RunAction,
			ETriggerEvent::Triggered,
			this,
			&AMyCharacter::StartRunning);

		EnhancedInputComponent->BindAction(
			RunAction,
			ETriggerEvent::Started,
			this,
			&AMyCharacter::StartRunning);

		EnhancedInputComponent->BindAction(
			RunAction,
			ETriggerEvent::Completed,
			this,
			&AMyCharacter::StopRunning);

	}

	PlayerInputComponent->BindKey(
		EKeys::E,
		IE_Pressed,
		this,
		&AMyCharacter::InteractWithLookedAtObject);
}

AActor* AMyCharacter::FindClosestInteractable()
{
	TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes;
	ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldDynamic));
	ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldStatic));
	ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_PhysicsBody));

	TArray<AActor*> OverlappingActors;
	const FVector InteractionCenter = GetActorLocation() - FVector(
		0.f,
		0.f,
		GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UKismetSystemLibrary::SphereOverlapActors(
		this,
		InteractionCenter,
		InteractionRadius,
		ObjectTypes,
		AActor::StaticClass(),
		TArray<AActor*>{this},
		OverlappingActors);

	AActor* ClosestInteractable = nullptr;
	float ClosestDistanceSquared = TNumericLimits<float>::Max();
	for (AActor* Actor : OverlappingActors)
	{
		if (!IsValid(Actor) || !Actor->Implements<UInteractableInterface>())
		{
			continue;
		}

		if (const AMachineBase* Machine = Cast<AMachineBase>(Actor); Machine && !Machine->bCanInteract)
		{
			continue;
		}

		if (const AElectricityMachineBase* ElectricityMachine = Cast<AElectricityMachineBase>(Actor);
			ElectricityMachine && !ElectricityMachine->bCanInteract)
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Actor->GetActorLocation());
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ClosestInteractable = Actor;
		}
	}

	return ClosestInteractable;
}

void AMyCharacter::UpdateInteractionPrompt()
{
	if (IsValid(ActiveInteractionMachine))
	{
		TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes;
		ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldDynamic));
		ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldStatic));
		ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_PhysicsBody));

		TArray<AActor*> OverlappingActors;
		const FVector InteractionCenter = GetActorLocation() - FVector(
			0.f,
			0.f,
			GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		UKismetSystemLibrary::SphereOverlapActors(
			this,
			InteractionCenter,
			InteractionRadius,
			ObjectTypes,
			AActor::StaticClass(),
			TArray<AActor*>{this},
			OverlappingActors);

		if (!OverlappingActors.Contains(ActiveInteractionMachine))
		{
			if (IsValid(ActiveMachineWidget))
			{
				ActiveMachineWidget->RemoveFromParent();
				if (CurrentWidget == ActiveMachineWidget)
				{
					CurrentWidget = nullptr;
					if (APlayerController* PC = Cast<APlayerController>(GetController()))
					{
						PC->SetInputMode(FInputModeGameOnly());
						PC->bShowMouseCursor = false;
					}
				}
			}

			ActiveInteractionMachine = nullptr;
			ActiveMachineWidget = nullptr;
		}
	}

	if (!InteractionPromptWidget)
	{
		return;
	}

	const bool bShouldShowPrompt = IsValid(FindClosestInteractable());
	const ESlateVisibility DesiredVisibility = bShouldShowPrompt
		? ESlateVisibility::Visible
		: ESlateVisibility::Hidden;
	if (InteractionPromptWidget->GetVisibility() != DesiredVisibility)
	{
		InteractionPromptWidget->SetVisibility(DesiredVisibility);
	}
}

void AMyCharacter::InteractWithLookedAtObject()
{
	if (AActor* ClosestInteractable = FindClosestInteractable())
	{
		UUserWidget* PreviousWidget = CurrentWidget;
		IInteractableInterface::Execute_Interact(ClosestInteractable);

		const bool bIsMachine = Cast<AMachineBase>(ClosestInteractable) != nullptr ||
			Cast<AElectricityMachineBase>(ClosestInteractable) != nullptr;
		if (bIsMachine && CurrentWidget != PreviousWidget && IsValid(CurrentWidget))
		{
			ActiveInteractionMachine = ClosestInteractable;
			ActiveMachineWidget = CurrentWidget;
		}
	}
}

void AMyCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();

	AddMovementInput(
		GetActorForwardVector(),
		MovementVector.Y
	);

	AddMovementInput(
		GetActorRightVector(),
		MovementVector.X
	);
}


void AMyCharacter::Look(const FInputActionValue& Value)
{
	
	FVector2D LookAxis = Value.Get<FVector2D>();

	AddControllerYawInput(LookAxis.X);

	AddControllerPitchInput(LookAxis.Y);
}


void AMyCharacter::StartJump(const FInputActionValue& Value)
{
	Jump();
}

void AMyCharacter::StopJump(const FInputActionValue& Value)
{
	StopJumping();
}

void AMyCharacter::StartRunning(const FInputActionValue& Value)
{
	if (Stamina > 0.f)
	{
		bIsRunning = true;
		SetActorTickEnabled(true);
		
		GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
		
	}
}


void AMyCharacter::StopRunning(const FInputActionValue& Value)
{
	bIsRunning = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}


void AMyCharacter::UseOxygen() {
	if (!bSaveZone && Oxygen > 0.0f) {
		Oxygen = FMath::Max(0.0f, Oxygen - CurrentDrainRate);
		UpdateDamageOverlay();

	}

	if (Oxygen <= 0) {
		const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(this, true);
		if (!CurrentLevelName.IsEmpty())
		{
			UGameplayStatics::OpenLevel(this, FName(*CurrentLevelName));
		}
	}
}


bool AMyCharacter::UseItem(FName ItemID, int32 Amount) {
	if (Amount <= 0)
	{
		return false;
	}

	for (int32 i = 0; i < Inventory.Num(); i++)
	{
		if (Inventory[i].ItemID == ItemID)
		{
			if (Inventory[i].Amount < Amount)
			{
				return false;
			}

			Inventory[i].Amount -= Amount;

			if (Inventory[i].Amount <= 0)
			{
				Inventory.RemoveAt(i);
			}

			return true;
		}
	}

	return false;
}

float AMyCharacter::GetItemWeight(FName ItemID) const {
	if (!ItemDataTable) {
		return 1.0f;
	}
	FString Context;
	FItemData* Row = ItemDataTable->FindRow<FItemData>(ItemID, Context);
	if (Row) { 
		return Row->Weight; }
	return 1.0f;
}

float AMyCharacter::GetTotalWeight() const {
	float Total = 0.0f;
	for (const FItem& Item : Inventory) {
		Total += GetItemWeight(Item.ItemID) * Item.Amount;
	}
	return Total;
}

void AMyCharacter::AddItem(FName ItemID, int32 Amount) {
	if (ItemID.IsNone() || Amount <= 0)
	{
		return;
	}

	float ItemWeight = GetItemWeight(ItemID);
	float NewTotalWeight = GetTotalWeight() + ItemWeight * Amount;
	if (NewTotalWeight > MaxWeight) {
		return;
	}

	if (EquipMiningTool(ItemID))
	{
	}

	if (ItemDataTable)
	{
		FString Context;
		if (const FItemData* ItemRow = ItemDataTable->FindRow<FItemData>(ItemID, Context))
		{
			if (ItemRow->Category == FName(TEXT("Tank")))
			{
				UpgradeOxygenTank();
			}
		}
	}

	for (FItem& tmp : Inventory) {
		if (tmp.ItemID == ItemID) {
			tmp.Amount += Amount;
			OnInventoryChanged();
			return;
		}
	}

	FItem tmp;
	tmp.ItemID = ItemID;
	tmp.Amount = Amount;
	Inventory.Add(tmp);
	OnInventoryChanged();
}


bool AMyCharacter::EquipMiningTool(FName ItemID)
{
	if (ItemID.IsNone())
	{
		return false;
	}

	for (const FMiningToolData& Tool : MiningTools)
	{
		if (Tool.ItemID == ItemID)
		{
			EquippedToolItemID = ItemID;
			return true;
		}
	}

	return false;
}


bool AMyCharacter::FindItem(int32 Amount, FName ItemID) {
	for (int32 i = 0; i < Inventory.Num(); i++)
	{
		if (Inventory[i].ItemID == ItemID)
		{
			

			if (Inventory[i].Amount >= Amount)
			{
				return true;
			}

			break;
		}
	}
	return false;
}

int32 AMyCharacter::GetItemAmount(FName ItemID) const
{
	for (const FItem& Item : Inventory)
	{
		if (Item.ItemID == ItemID)
		{
			return Item.Amount;
		}
	}

	return 0;
}

void AMyCharacter::UpgradeStrength()
{
	Strength++;
}

int32 AMyCharacter::GetMiningToolTier() const
{
	for (const FMiningToolData& Tool : MiningTools)
	{
		if (Tool.ItemID == EquippedToolItemID)
		{
			return FMath::Max(0, Tool.Tier);
		}
	}

	return FMath::Max(0, Strength);
}

int32 AMyCharacter::GetMiningDamage() const
{
	for (const FMiningToolData& Tool : MiningTools)
	{
		if (Tool.ItemID == EquippedToolItemID)
		{
			return FMath::Max(0, Tool.Damage);
		}
	}

	return 1;
}


void AMyCharacter::AddOxygen()
{
	Oxygen = FMath::Min(Oxygen + 0.5f, MaxOxygen);
	UpdateDamageOverlay();
}

void AMyCharacter::UpdateDamageOverlay()
{
	const float OxygenRatio = MaxOxygen > 0.0f
		? FMath::Clamp(Oxygen / MaxOxygen, 0.0f, 1.0f)
		: 0.0f;
	const float MissingOxygenRatio = 1.0f - OxygenRatio;
	if (DamageOverlayWidget)
	{
		DamageOverlayWidget->SetDamageOpacity(MissingOxygenRatio * MaxDamageOverlayOpacity);
	}

	if (MissingOxygenRatio > 0.5f) {
		const float CurrentBlurStrength = (MissingOxygenRatio-0.5f) * BlurStrength;
		OnOxygenChanged(OxygenRatio, CurrentBlurStrength);
	}
}

bool AMyCharacter::UpgradeOxygenTank()
{
	if (!OxygenTanksDataTable)
	{
		return false;
	}

	const FString CurrentTankString = CurrentTankID.ToString();
	const FString Prefix = TEXT("OxygenTank");
	if (!CurrentTankString.StartsWith(Prefix))
	{
		return false;
	}

	const int32 CurrentTankNumber = FCString::Atoi(*CurrentTankString.RightChop(Prefix.Len()));
	if (CurrentTankNumber <= 0)
	{
		return false;
	}

	const FName NextTankID(*FString::Printf(TEXT("%s%d"), *Prefix, CurrentTankNumber + 1));
	FString Context;
	const FOxygenTankData* NextTank = OxygenTanksDataTable->FindRow<FOxygenTankData>(NextTankID, Context);
	if (!NextTank)
	{
		return false;
	}

	CurrentTankID = NextTank->TankID.IsNone() ? NextTankID : NextTank->TankID;
	MaxOxygen = NextTank->OxygenCapacity;
	CurrentDrainRate = NextTank->DrainRate;
	Oxygen = FMath::Min(Oxygen, MaxOxygen);

	return true;
}

//bool AMyCharacter::RefillOxygenAtLookedAtGenerator()
//{
//	AOxygenGenerator* Generator = Cast<AOxygenGenerator>(LookedAtActor);
//	return Generator && Generator->RefillOxygen(this);
//}