// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "TailAITypes.generated.h"
/**
 * 
 */
UENUM(BlueprintType)
enum class ETailBotAction : uint8
{
	None     UMETA(DisplayName = "None"),
	Flee     UMETA(DisplayName = "Flee"),
	Chase    UMETA(DisplayName = "Chase"),
	Vending  UMETA(DisplayName = "Vending"),
	Roam     UMETA(DisplayName = "Roam")
};
