// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataAsset.h"
#include "Attributes/GMCAttributeClamp.h"
#include "Replication/SyncSettings.h" // EGMC_CombineMode
#include "GMCAttributesData.generated.h"

/** Used only in the AttributesData Data Asset to instantiate attributes. */
USTRUCT()
struct FAttributeData{
	GENERATED_BODY()
	
	/** i.e. Attribute.Health */
	UPROPERTY(EditDefaultsOnly, meta=(Categories="Attribute"), Category = "GMCAbilitySystem")
	FGameplayTag AttributeTag;

	// When true, the attribute starts at its resolved upper clamp instead of DefaultValue.
	// Requires Clamp.Max (literal) or Clamp.MaxAttributeTag to be set. When set, DefaultValue
	// is ignored. Re-evaluated on each Init() — works with MaxAttributeTag-based clamps via
	// the two-pass init in UGMC_AbilitySystemComponent.
	UPROPERTY(EditDefaultsOnly, Category = "GMCAbilitySystem")
	bool bStartFull = false;

	UPROPERTY(EditDefaultsOnly, Category = "GMCAbilitySystem", meta = (EditCondition = "!bStartFull", EditConditionHides))
	float DefaultValue = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "GMCAbilitySystem")
	FAttributeClamp Clamp;

	/** Should the variable be bound to the GMC? If False, it will be replicated normally and CANNOT be used for
	 * prediction. */
	UPROPERTY(EditDefaultsOnly, Category = "GMCAbilitySystem")
	bool bGMCBound = true;

	/** Combine mode for this attribute's GMC bind (applied to BOTH Value and RawValue).
	 *
	 * Default CombineIfUnchanged = legacy behaviour: any per-tick change to the attribute forces its own
	 * (uncombined) client move, so a discrete change lands on its own move boundary for replay.
	 *
	 * Set to AlwaysCombine for an attribute that changes continuously every prediction tick (e.g. a per-frame
	 * Stamina drain/regen). Such an attribute otherwise defeats GMC move-combining every frame (about twice the
	 * client->server moves = dedicated-server cost). The client re-runs a combined move from its InputState over
	 * the summed dt: AlwaysCombine keeps the value at the start of the window, the one the server starts from.
	 *
	 * Never AlwaysCombineOverwrite for a server-authoritative attribute: it writes the value of the LAST merged
	 * move into that InputState, so the client re-integrates the window from a later value and diverges by one
	 * move of drain/regen. Validate any change by client correction count (LogGMCReplication "was not valid"),
	 * never by dedicated-server FPS. */
	UPROPERTY(EditDefaultsOnly, Category = "GMCAbilitySystem")
	EGMC_CombineMode ValueCombineMode = EGMC_CombineMode::CombineIfUnchanged;

	/** Absolute difference allowed between the client and the server value before a correction (applied to BOTH
	 * Value and RawValue). 0 = GMC default (1e-6, bit-exact above 16).
	 *
	 * Set it only for an attribute integrated every move (e.g. Stamina drain/regen): a lost client move makes the
	 * server run two moves as one, x + r*(dt1+dt2) instead of x + r*dt1 + r*dt2, which differs by one float ULP.
	 * Keep it below one move of the smallest real change, so a true divergence still corrects. */
	UPROPERTY(EditDefaultsOnly, Category = "GMCAbilitySystem", meta = (ClampMin = "0", UIMin = "0", UIMax = "0.01"))
	float ValueValidationTolerance = 0.f;
};

/**
 * 
 */
UCLASS()
class GMCABILITYSYSTEM_API UGMCAttributesData : public UPrimaryDataAsset{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category="AttributeData", meta=(TitleProperty="{AttributeTag} ({DefaultValue})"))
	TArray<FAttributeData> AttributeData;
};
