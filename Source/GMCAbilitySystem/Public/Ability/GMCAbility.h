#pragma once
#include "GameplayTagContainer.h"
#include "GMCAbilityData.h"
#include "GMCAbilitySystem.h"
#include "GameplayTaskOwnerInterface.h"
#include "GMCAbilityComponent.h"

#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5
#include "StructUtils/InstancedStruct.h"  // UE 5.5+
#else
#include "InstancedStruct.h"              // UE 5.4 and earlier
#endif

#include "Effects/GMCAbilityEffect.h"
#include "GMCAbility.generated.h"

UENUM(BlueprintType)
enum class EAbilityState : uint8
{
	PreExecution,
	Initialized,
	Running UMETA(Hidden, DisplayName="DEPRECATED: never assigned"),
	Waiting UMETA(Hidden, DisplayName="DEPRECATED: never assigned"),
	Ended
};


// Forward Declarations
class UGMC_AbilitySystemComponent;
class UGMCAbilityTaskBase;
class UGMC_MovementUtilityCmp;

UCLASS(Blueprintable, BlueprintType)
class GMCABILITYSYSTEM_API UGMCAbility : public UObject, public IGameplayTaskOwnerInterface
{
	GENERATED_BODY()

public:
	
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual UWorld* GetWorld() const override;


	//// Ability State
	// EAbilityState. Use Getters/Setters
	UPROPERTY(BlueprintReadOnly, Category = "GMCAbilitySystem")
	EAbilityState AbilityState = EAbilityState::PreExecution;

	// Data used to execute this ability
	UPROPERTY(BlueprintReadOnly, Category = "GMCAbilitySystem")
	FGMCAbilityData AbilityData;

	// Assign a new, incrementing, Task ID
	UFUNCTION()
	int GetNextTaskID(){TaskIDCounter += 1;
		return TaskIDCounter;}

	bool IsActive() const;

	int GetAbilityID() const {return AbilityID;};
	
	UPROPERTY()
	TMap<int, UGMCAbilityTaskBase*> RunningTasks;

	void RegisterTask(int Id, UGMCAbilityTaskBase* Task) {RunningTasks.Add(Id, Task);}
	void TickTasks(float DeltaTime);
	void AncillaryTickTasks(float DeltaTime);

	// Multi-line diagnostic snapshot of this ability and every registered task (state,
	// completion, heartbeat counters/ages). Built for the [AbilityCut]/[TaskDiag] logs that
	// fire when an ability dies abnormally — answers "what was still running, what had the
	// server/client seen, and were we replaying" without needing a debugger attached.
	FString GetAbilityCutDiagnostics() const;
	
	void Execute(UGMC_AbilitySystemComponent* InAbilityComponent, int InAbilityID, const UInputAction* InputAction = nullptr);
	
	// Called by AbilityComponent (this is a prediction tick so should be used for movement)
	virtual void Tick(float DeltaTime);
	
	// Called by AbilityComponent from AncillaryTick (won't be rolled back on mispredictions)
	virtual void AncillaryTick(float DeltaTime);
	
	UFUNCTION(BlueprintNativeEvent, meta=(DisplayName="Tick Ability"), Category="GMCAbilitySystem|Ability")
	void TickEvent(float DeltaTime);

	UFUNCTION(BlueprintNativeEvent, meta=(DisplayName="Ancillary Tick Ability"), Category="GMCAbilitySystem|Ability")
	void AncillaryTickEvent(float DeltaTime);

	UFUNCTION(BlueprintNativeEvent, meta=(DisplayName="Ability PreExecution Check"), Category="GMCAbilitySystem|Ability")
	bool PreExecuteCheckEvent();

	// Declare an effect, that will allow to automatically end it when the ability ends
	void DeclareEffect(int OutEffectHandle, EGMCAbilityEffectQueueType EffectType);

	UFUNCTION()
	virtual bool PreBeginAbility();
	
	// Entered only by an ability that survived its activation broadcast (PreBeginAbility sets Initialized,
	// broadcasts OnAbilityActivated and refuses the activation if a listener cancelled it); a cancel from
	// inside CancelConflictingAbilities / BeginAbilityEvent is still possible and ends the ability inside
	// Super. An override whose work after Super creates tasks, declares effects or commits a cost must
	// check AbilityState first: `Super::BeginAbility(); if (AbilityState == EAbilityState::Ended) return;`.
	UFUNCTION()
	virtual void BeginAbility();

	UFUNCTION(BlueprintNativeEvent, meta=(DisplayName="Begin Ability", Keywords = "BeginPlay"), Category="GMCAbilitySystem|Ability")
	void BeginAbilityEvent();

	UFUNCTION(BlueprintCallable, meta=(DisplayName="End Ability"), Category="GMCAbilitySystem|Ability")
	virtual void EndAbility();

	/** The abnormal end: FinishEndAbility (tasks ended, declared effects removed, chain hooks
	 * ApplyEffectOnEnd / RemoveEffectOnEnd run), then CancelAbilityEvent and OnAbilityCancelled.
	 * No EndAbilityEvent, no OnAbilityEnded, no chain window; CancelAbilityEvent and
	 * OnAbilityCancelled fire instead. Used by every interruption: confirm timeout, server
	 * force-end, task watchdog, CancelAbilitiesWithTag, an effect's CancelAbilityOn*,
	 * EndAbilityOn*Query and EndOtherAbilitiesQuery. EndAbility is for an ability that completed. */
	UFUNCTION(BlueprintCallable, meta=(DisplayName="Cancel Ability"), Category="GMCAbilitySystem|Ability")
	virtual void CancelAbility();

	UFUNCTION(BlueprintNativeEvent, meta=(DisplayName="End Ability"), Category="GMCAbilitySystem|Ability")
	void EndAbilityEvent();

	/** Fired by CancelAbility after FinishEndAbility: the abnormal-end hook (stop loops, hide cosmetics).
	 * EndAbilityEvent is the natural-end hook; an ability that must clean up on both paths implements both.
	 * Not fired for an activation refused in PreBeginAbility (the ability never began). */
	UFUNCTION(BlueprintNativeEvent, meta=(DisplayName="Cancel Ability"), Category="GMCAbilitySystem|Ability")
	void CancelAbilityEvent();

	UFUNCTION(BlueprintPure, Category="GMCAbilitySystem|Ability")
	AActor* GetOwnerActor() const;

	/** Get the Pawn associated with ability if applicable. */
	UFUNCTION(BlueprintPure, Category="GMCAbilitySystem|Ability")
	AGMC_Pawn* GetOwnerPawn() const;

	/** Get the Player Controller associated with the owning pawn if applicable. */
	UFUNCTION(BlueprintPure, Category="GMCAbilitySystem|Ability")
	AGMC_PlayerController* GetOwningPlayerController() const;

	// Get Ability Owner Attribute value by Name from a passed AbilityComponent
	UFUNCTION(BlueprintPure, Category="GMCAbilitySystem|Ability")
	float GetOwnerAttributeValueByTag(FGameplayTag AttributeTag) const;

	UFUNCTION(BlueprintCallable, Category="GMCAbilitySystem|Ability")
	void SetOwnerJustTeleported(bool bValue);

	// Tag to identify this ability. Required for setting cooldowns.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Ability"), Category = "GMCAbilitySystem")
	FGameplayTag AbilityTag;

	// An Effect that modifies attributes when the ability is activated. PreBeginAbility refuses an
	// activation the owner cannot afford (CanAffordAbilityCost with its default DeltaTime: a Ticking or
	// Periodic cost is judged over one second at activation). The attributes it reads and spends should
	// be GMC-bound: the gate runs on both sides, and an unbound attribute can differ between client and
	// server (a Warning is logged once per ability class).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GMCAbilitySystem")
	TSubclassOf<UGMCAbilityEffect> AbilityCost;

	// How long in seconds ability should go on cooldown when activated
	// Requires AbilityTag to be set
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GMCAbilitySystem")
	float CooldownTime = 0.f;

	// If true, the ability will apply the Cooldown when activated
	// If false, the ability will NOT apply the Cooldown when the ability begins
	// You can still apply the cooldown manually with CommitAbilityCooldown or CommitAbilityCostAndCooldown
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GMCAbilitySystem")
	bool bApplyCooldownAtAbilityBegin{true};

	// If true, more than one instance of this ability can be active at once. If false, the actual activation (but not
	// the queuing) of an ability will fail if the ability already is active.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GMCAbilitySystem")
	bool bAllowMultipleInstances {false};
	
	// True when every attribute the AbilityCost touches would still be >= 0 after all of its modifiers
	// (judged per attribute over the whole cost: two drains on one attribute add up, a Set is absolute).
	// DeltaTime scales a time-based cost; the activation gate uses the default, so a Ticking or Periodic
	// cost is judged over one second at activation.
	UFUNCTION(BlueprintPure, Category = "GMCAbilitySystem")
	virtual bool CanAffordAbilityCost(float DeltaTime = 1.f) const;

	// Apply the effects in AbilityCost and (Re-)apply the CooldownTime of this ability
	// Warning : Will apply CooldownTime regardless of already being on cooldown
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual void CommitAbilityCostAndCooldown();
	
	// (Re-)Apply the CooldownTime of this ability
	// Warning : Will apply CooldownTime regardless of already being on cooldown
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual void CommitAbilityCooldown();
	
	// Apply the effects in AbilityCost. A non-Instant cost is declared so it ends with the ability.
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual void CommitAbilityCost();

	// Remove the ability cost effect now (if applicable); a declared cost would also end with the ability.
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual void RemoveAbilityCost();

	// Per attribute, the sum of what the AbilityCost modifiers would apply now (attribute-sourced values
	// and Conditions resolved against the owner). Without an owner (a class default object, e.g. for a
	// hotbar or tooltip) each modifier's raw value is summed per attribute instead: Conditions are not
	// resolved and an attribute-, custom- or externally-sourced value contributes 0.
	UFUNCTION(BlueprintPure, Category = "GMCAbilitySystem")
	TMap<FGameplayTag, float> GetAbilityCostValues() const;

	// Live modifying the BlockOtherAbility tags
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual void ModifyBlockOtherAbility(FGameplayTagContainer TagToAdd, FGameplayTagContainer TagToRemove);

	// Reset the BlockOtherAbility tags to the default values
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual void ResetBlockOtherAbility();

	// Live toggle for bBlockAllOtherAbilities, e.g. to open the gate during a
	// recovery phase after blocking through a windup.
	UFUNCTION(BlueprintCallable, Category = "GMCAbilitySystem")
	virtual void SetBlockAllOtherAbilities(bool bBlockAll);

	// GMC_AbilitySystemComponent that owns this ability
	UPROPERTY(BlueprintReadOnly, Category = "GMCAbilitySystem")
	UGMC_AbilitySystemComponent* OwnerAbilityComponent;

	// The GMC Movement Component on the same actor as OwnerAbilityComponent
	UFUNCTION(BlueprintPure, Category = "GMCAbilitySystem")
	UGMC_MovementUtilityCmp* GetOwnerMovementComponent() const {return OwnerAbilityComponent ? OwnerAbilityComponent->GMCMovementComponent : nullptr; };
	
	UPROPERTY(BlueprintReadOnly, Category = "GMCAbilitySystem")
	TObjectPtr<const UInputAction> AbilityInputAction;

	// Pass data into the Task
	void HandleTaskData(int TaskID, FInstancedStruct TaskData);

	void HandleTaskHeartbeat(int TaskID);

	// UFUNCTION(BlueprintCallable)
	// bool HasAuthority();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "GMCAbilitySystem")
	bool AbilityEnded() {return AbilityState == EAbilityState::Ended;};

	// Tags
	// Tags that the owner must have to activate the ability. BeginAbility will not be called if the owner does not have these tags.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem")
	FGameplayTagContainer ActivationRequiredTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem")
	// Tags that the owner must not have to activate ability. BeginAbility will not be called if the owner has these tags.
	FGameplayTagContainer ActivationBlockedTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem", meta=(Categories="Ability"))
	// Cancel Abilities with these tags when this ability is activated
	FGameplayTagContainer CancelAbilitiesWithTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem", meta=(Categories="Ability"))
	// Prevent Abilities with these tags from activating when this ability is activated
	FGameplayTagContainer BlockOtherAbility;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem", meta=(Categories="Ability"))
	// If those ability are active, they will prevent this ability from activating
	FGameplayTagContainer BlockedByOtherAbility;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem")
	// While this ability is active, no other ability may activate unless its
	// AbilityTag matches BlockAllAllowedTags. Checked in IsAbilityTagBlocked,
	// so it gates every activation path (normal, client-auth, queue replay).
	bool bBlockAllOtherAbilities = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem", meta=(Categories="Ability"))
	// Exceptions to bBlockAllOtherAbilities: candidates whose AbilityTag matches
	// any of these (hierarchical) may still activate while this ability runs.
	FGameplayTagContainer BlockAllAllowedTags;

	// Effect classes to apply when this ability ends (whether via EndAbility or CancelAbility).
	// Each entry is applied via ApplyAbilityEffectShort using a queue type chosen at runtime:
	// Predicted while inside a GMC tick (movement/ancillary) or Standalone, PredictedQueued
	// otherwise. Symmetric with the existing CancelAbilityOnEnd (effects-side equivalent).
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GMCAbilitySystem|Chain")
	TArray<TSubclassOf<UGMCAbilityEffect>> ApplyEffectOnEnd;

	// EffectTags to remove from the owner when this ability ends. Each tag matches active
	// effects via RemoveEffectByTagSafe (NumToRemove = -1, removes all matching). Same queue
	// type policy as ApplyEffectOnEnd.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GMCAbilitySystem|Chain", meta = (Categories = "Effect"))
	FGameplayTagContainer RemoveEffectOnEnd;

	// Chain window: on NATURAL EndAbility (not CancelAbility), the ASC applies an
	// internally-built transient effect (EffectTag = ChainWindowTag, grants
	// ChainWindowTag, Duration = ChainWindowDuration, bUniqueByEffectTag: the window
	// is Persistent so it has no deferred end; a re-grant while a window is open is
	// rejected and the window keeps its original expiry). While the tag is up, the
	// next chain stage's ActivationRequiredTags can pass. None = no window granted.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GMCAbilitySystem|Chain")
	FGameplayTag ChainWindowTag;

	// Seconds the chain window tag stays granted after this ability ends.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GMCAbilitySystem|Chain")
	float ChainWindowDuration = 0.f;

	// Window effects matching these tags are removed on successful activation
	// (BeginAbility, after every gate passed). A denied/cancelled activation
	// consumes nothing — the chain window survives a whiffed press.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "GMCAbilitySystem|Chain")
	FGameplayTagContainer ChainConsumeWindowTags;

	/**
	 * Cancels active abilities based on specific conditions.
	 *
	 * This method performs the cancellation of abilities on the owner ability component depending on the tags specified in
	 * `CancelAbilitiesWithTag` and `EndOtherAbilitiesQuery`. It also prevents an ability from unintentionally canceling itself.
	 *
	 * Abilities are checked and cancelled (abnormal end: no end event, no chain window) as follows:
	 * - Each tag in `CancelAbilitiesWithTag` is evaluated against the current ability tag (`AbilityTag`). If the tag matches,
	 *   the current ability is skipped.
	 * - Calls `CancelAbilitiesByTag` on the owner ability component for abilities matching a tag in `CancelAbilitiesWithTag`.
	 * - Iterates through the active abilities in the owner ability component and checks if they match the query in
	 *   `EndOtherAbilitiesQuery`. If a match is found, those abilities are set to pending cancel (cancelled on their next Tick).
	 *
	 */
	virtual void CancelConflictingAbilities();
	
	/** 
	 * If true, activate on movement tick, if false, activate on ancillary tick. Defaults to true.
	 * Should be set to false for actions that should not be replayed on mispredictions. i.e. firing a weapon
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem")
	bool bActivateOnMovementTick = true; 

	UFUNCTION()
	void ServerConfirm();

	UFUNCTION()
	void SetPendingEnd();

	// Cancel on the next Tick (same deferral as SetPendingEnd, abnormal end); takes precedence over a
	// pending natural end in the same tick.
	UFUNCTION()
	void SetPendingCancel();

	// --------------------------------------
	//	IGameplayTaskOwnerInterface
	// --------------------------------------	
	virtual UGameplayTasksComponent* GetGameplayTasksComponent(const UGameplayTask& Task) const override;
	virtual AActor* GetGameplayTaskOwner(const UGameplayTask* Task) const override;
	virtual AActor* GetGameplayTaskAvatar(const UGameplayTask* Task) const override;
	virtual void OnGameplayTaskInitialized(UGameplayTask& Task) override;
	virtual void OnGameplayTaskActivated(UGameplayTask& Task) override;
	virtual void OnGameplayTaskDeactivated(UGameplayTask& Task) override;

	// Returns true if the server has confirmed this ability activation.
	bool IsServerConfirmed() const { return bServerConfirmed; }

	// Local activation time, in ActionTimer units. Diagnostics only: subtract it from the
	// component's ActionTimer to age an instance that is holding a gate.
	double GetClientStartTime() const { return ClientStartTime; }
	double GetClientConfirmStartTime() const { return ClientConfirmStartTime; }

	// Ability sync (client/server convergence). Set by the component when the instance is created.
	// The bound-queue activation operation that created this instance (0 = none: a direct activation).
	int32 GetSourceOperationID() const { return SourceOperationID; }
	// Index of this ability's class among the input tag's granted candidates for that operation.
	int32 GetSourceCandidateIndex() const { return SourceCandidateIndex; }
	// Created on the authority without an operation: no client twin, never synced.
	bool IsServerOnly() const { return bServerOnly; }
	// Created through the client-authorized activation path: exempt from the client confirm timeout.
	bool IsClientAuthorized() const { return bClientAuthorized; }
	// Covered instances have a twin on the other side of an owning-client connection and converge with it.
	bool IsCovered() const { return SourceOperationID != 0 && !bServerOnly; }
	// True once the activation passed every gate of PreBeginAbility and its activation broadcast, i.e. the
	// ability began (it may have ended since). False for an activation refused there.
	bool HasPassedActivationGates() const { return bPassedActivationGates; }
	// How the ability ended: Natural (EndAbility) or Cancelled (CancelAbility, a refused activation
	// included). Meaningful once AbilityState is Ended; the peer mirrors the end with this kind.
	EGMASAbilityEndKind GetEndKind() const { return EndKind; }

protected:

	// How long to wait for server to confirm ability before cancelling on client
	UPROPERTY(AdvancedDisplay, EditDefaultsOnly, BlueprintReadOnly, Category="GMCAbilitySystem")
	float ServerConfirmTimeout = 2.f;

private:

	void FinishEndAbility();

	int AbilityID = -1;
	int TaskIDCounter = -1;

	bool bServerConfirmed = false;

	bool bEndPending = false;
	bool bCancelPending = false;

	// Entry latch shared by EndAbility and CancelAbility, set for good at the top of the first call: the
	// first end wins, and exactly one hook set (end or cancel) fires for an ability.
	bool bEndRequested = false;

	// Unwind guard, set for good once FinishEndAbility starts. Defensive: both callers are latched by
	// bEndRequested, so it cannot trip today; kept as the backstop for "the unwind runs once".
	bool bFinishing = false;

	// [TaskDiag] census state (server-side diagnostics only, wall-clock): when this ability was
	// first observed Active with no live task (0 = has live tasks / not yet observed), and a
	// once-only latch for the stalled-ability log line. See UGMCAbility::AncillaryTick.
	double TasklessSinceTime = 0.0;
	bool bTasklessCensusLogged = false;

	// [TaskDiag] once-per-TaskID latch for the heartbeat divergence Warning — a long-lived
	// divergent task beats at 1/s for the rest of the ability's life; only the first beat
	// per ID warrants a Warning + full dump.
	TSet<int> WarnedDivergentTaskIDs;

	double ClientStartTime = 0.0;

	// Start stamp for the unconfirmed-activation timeout, taken from the component's confirm clock
	// (UGMC_AbilitySystemComponent::GetConfirmClock), never from ActionTimer, which re-bases to the
	// server clock when a client joins.
	double ClientConfirmStartTime = 0.0;

	// Ability sync source, written by UGMC_AbilitySystemComponent::TryActivateAbility before Execute.
	int32 SourceOperationID = 0;
	int32 SourceCandidateIndex = 0;
	bool bServerOnly = false;
	bool bClientAuthorized = false;

	// Set in PreBeginAbility right before BeginAbility: the server answers Confirmed for an instance
	// that began, Rejected for one refused at activation.
	bool bPassedActivationGates = false;

	// Set with the end latch by EndAbility (Natural) or CancelAbility (Cancelled).
	EGMASAbilityEndKind EndKind = EGMASAbilityEndKind::Natural;

	// Ability sync end bookkeeping, owned by the component: the end was reported to the peer (or
	// deliberately not), so it is reported at most once; the end was caused by the peer's own end or
	// answer, so it is not echoed back.
	bool bEndSyncNoted = false;
	bool bEndedByPeer = false;

	// Server: the owning client reported this instance ended. Applied with PeerEndKind once the confirm
	// clock reaches PeerEndAt, unless the server's own moves end it first (0 = none pending).
	double PeerEndAt = 0.0;
	EGMASAbilityEndKind PeerEndKind = EGMASAbilityEndKind::Cancelled;

	friend class UGMC_AbilitySystemComponent;



	/** List of currently active tasks, do not modify directly */
	UPROPERTY()
	TArray<TObjectPtr<UGameplayTask>> ActiveTasks;

	UPROPERTY()
	UGMCAbilityEffect* AbilityCostInstance = nullptr;

	// A copy of the AbilityCost CDO wired to the owner for read-only modifier math, built once per
	// instance (both readers are BlueprintPure and may be polled every frame) and rebuilt if
	// AbilityCost changes. Outer is this ability, so it dies with it. Never applied.
	UPROPERTY(Transient)
	TObjectPtr<UGMCAbilityEffect> CostQueryEffect;

	// The cached query effect, built on first use. Null without a cost or owner. A (re)build warns once
	// per ability class about cost attributes that are not GMC-bound.
	UGMCAbilityEffect* GetCostQueryEffect();

	// Logs the not-GMC-bound attributes the cached cost reads or writes, once per ability class.
	void WarnUnboundCostAttributes() const;

	// Per attribute the cost touches, the value it would leave: the current Value walked through every
	// resolved modifier in order (Set / SetReplace absolute, AddPercentageOfBase scales, the rest
	// accumulate), as the permanent apply path does. CanAffordAbilityCost and GetAbilityCostValues read it.
	TMap<FGameplayTag, float> ProjectAbilityCost(float DeltaTime) const;

	bool IsOnCooldown() const;

public:
	FString ToString() const{
		return FString::Printf(TEXT("[name: %s] [Tag %s] (%s) | NumTasks %d"), *GetName().Left(30), *AbilityTag.ToString(), *EnumToString(AbilityState), RunningTasks.Num());
	}

		UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem")
	// Container for a more generalized definition of abilities
	FGameplayTagContainer AbilityDefinition;

	
	TMap<int, EGMCAbilityEffectQueueType> DeclaredEffect;

	// EffectTag of each declared effect, kept as a fallback key. A replay rebuilds ActiveEffects from
	// the server snapshot under new ids, so the declared id alone can stop resolving.
	TMap<int, FGameplayTag> DeclaredEffectTags;

		// Queries
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem", meta=(DisplayName="Activation Tags Query"))
	// query must match at activation
	FGameplayTagQuery ActivationQuery;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem", meta=(DisplayName="Cancel Ability via Definition Query"))
	// Cancel (abnormal end) every active ability whose AbilityDefinition matches when this ability begins
	FGameplayTagQuery EndOtherAbilitiesQuery;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GMCAbilitySystem", meta=(DisplayName="End Other Abilities On Begin (Definition Query)"))
	// At BeginAbility, every active ability whose AbilityDefinition matches is cancelled. It
	// blocks nothing; the name is kept for asset compatibility.
	FGameplayTagQuery BlockOtherAbilitiesQuery;

	UFUNCTION(BlueprintCallable, Category = "GMAS|Abilities|Queries")
	void ModifyBlockOtherAbilitiesViaDefinitionQuery(const FGameplayTagQuery& NewQuery);

};

