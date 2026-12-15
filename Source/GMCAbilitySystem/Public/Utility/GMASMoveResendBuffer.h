#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"

// Client: payloads that a move carried once and that the server did not acknowledge yet, oldest first. Each later move
// carries copies of the two oldest in its resend slots, so a lost move delays a payload instead of losing it.
// The receiving side must run each key once: a copy of a payload that already ran is a normal event.
struct GMCABILITYSYSTEM_API FGMASMoveResendBuffer
{
	using FDescribePayload = FString (*)(const FInstancedStruct& Payload);

	// LogTag names the log lines. MaxResendSeconds: the receiving side must still accept a payload this late.
	FGMASMoveResendBuffer(const TCHAR* InLogTag, double InMaxResendSeconds, FDescribePayload InDescribe)
		: LogTag(InLogTag), MaxResendSeconds(InMaxResendSeconds), Describe(InDescribe)
	{
	}

	// Key: non-zero, unique per payload for the receiving side.
	void Add(const FInstancedStruct& Payload, int32 Key);

	// Stops the expired payloads, then writes the two oldest payloads other than ExcludedKey into the slots.
	// An unused slot is reset (an invalid struct and key 0).
	void FillSlots(FInstancedStruct& SlotA, int32& KeyA, FInstancedStruct& SlotB, int32& KeyB, int32 ExcludedKey);

	// The server executed a move that carried these keys.
	void Acknowledge(TConstArrayView<int32> Keys);

	void Reset() { Entries.Reset(); }
	bool IsEmpty() const { return Entries.IsEmpty(); }

private:
	struct FEntry
	{
		FInstancedStruct Payload;
		int32 Key = 0;
		double QueuedRealTime = 0.0;
	};

	TArray<FEntry> Entries;
	const TCHAR* LogTag;
	double MaxResendSeconds;
	FDescribePayload Describe;
};
