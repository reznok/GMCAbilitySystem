#include "Utility/GMASMoveResendBuffer.h"

#include "GMCAbilitySystem.h"

void FGMASMoveResendBuffer::Add(const FInstancedStruct& Payload, int32 Key)
{
	if (Key == 0 || Entries.ContainsByPredicate([Key](const FEntry& Entry) { return Entry.Key == Key; }))
	{
		return;
	}
	Entries.Add({Payload, Key, FPlatformTime::Seconds()});
}

void FGMASMoveResendBuffer::FillSlots(FInstancedStruct& SlotA, int32& KeyA, FInstancedStruct& SlotB, int32& KeyB, int32 ExcludedKey)
{
	SlotA.Reset();
	KeyA = 0;
	SlotB.Reset();
	KeyB = 0;

	if (Entries.IsEmpty())
	{
		return;
	}

	constexpr int32 MaxUnacknowledged = 16;
	const double Now = FPlatformTime::Seconds();
	for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
	{
		const FEntry& Entry = Entries[Index];
		if (Now - Entry.QueuedRealTime > MaxResendSeconds || Index < Entries.Num() - MaxUnacknowledged)
		{
			// The server can have the payload already: only its acknowledgement is missing. A payload that never arrived
			// shows on the server side (task heartbeat watchdog, unknown AbilityID).
			UE_LOG(LogGMCAbilitySystem, Log,
				TEXT("[%s] Payload key=%d (%s): no acknowledgement after %.2f s, resend stopped, the server can have it already (%d pending)."),
				LogTag, Entry.Key, Describe ? *Describe(Entry.Payload) : TEXT(""), Now - Entry.QueuedRealTime, Entries.Num());
			Entries.RemoveAt(Index);
		}
	}

	// Oldest first: the receiving side runs the payloads in the order they were issued.
	for (const FEntry& Entry : Entries)
	{
		if (Entry.Key == ExcludedKey)
		{
			continue;
		}
		if (KeyA == 0)
		{
			SlotA = Entry.Payload;
			KeyA = Entry.Key;
		}
		else
		{
			SlotB = Entry.Payload;
			KeyB = Entry.Key;
			break;
		}
	}
}

void FGMASMoveResendBuffer::Acknowledge(TConstArrayView<int32> Keys)
{
	Entries.RemoveAll([Keys](const FEntry& Entry) { return Keys.Contains(Entry.Key); });
}
