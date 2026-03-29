// Copyright 2021, Revilian. All Rights Reserved.


#include "VTraceUtils.h"
#include <Engine/EngineTypes.h>
#include "PhysicsEngine/PhysicsSettings.h"
#include "DrawDebugHelpers.h"
#include "Engine.h"

static constexpr float KISMET_TRACE_DEBUG_IMPACTPOINT_SIZE = 16.f;

#if ENABLE_DRAW_DEBUG

float GServerDrawDebugColorTintStrengthUtils = 0.75f;
FLinearColor GServerDrawDebugColorTintUtils(0.0f, 0.0f, 0.0f, 1.0f);

FColor AdjustColorForServer(const FColor InColor)
{
	if (GServerDrawDebugColorTintStrengthUtils > 0.0f)
	{
		return FMath::Lerp(FLinearColor::FromSRGBColor(InColor), GServerDrawDebugColorTintUtils, GServerDrawDebugColorTintStrengthUtils).ToFColor(/*bSRGB=*/ true);
	}
	else
	{
		return InColor;
	}
}

bool CanDrawServerDebugInContext(const FWorldContext& WorldContext)
{
	return
		(WorldContext.WorldType == EWorldType::PIE) &&
		(WorldContext.World() != nullptr) &&
		(WorldContext.World()->GetNetMode() == NM_Client) &&
		(WorldContext.GameViewport != nullptr) &&
		(WorldContext.GameViewport->EngineShowFlags.ServerDrawDebug);
}

#define UE_DRAW_SERVER_DEBUG_ON_EACH_CLIENT(FunctionName, ...) \
		if (GIsEditor) \
		{ \
			for (const FWorldContext& WorldContext : GEngine->GetWorldContexts()) \
			{ \
				if (CanDrawServerDebugInContext(WorldContext)) \
				{ \
					FunctionName(WorldContext.World(), __VA_ARGS__); \
				} \
			} \
		}

void UVTraceUtils::DrawDebugSphereTraceMulti(const UWorld* World, const FVector& Start, const FVector& End,
	float Radius, bool bHit, const TArray<FHitResult>& OutHits, FLinearColor TraceColor, FLinearColor TraceHitColor,
	float Thickness)
{
	constexpr bool bPersistent = false;
	constexpr float LifeTime = 0.f;

	if (bHit && OutHits.Last().bBlockingHit)
	{
		// Red up to the blocking hit, green thereafter
		FVector const BlockingHitPoint = OutHits.Last().Location;
		DrawDebugSweptSphere(World, Start, BlockingHitPoint, Radius, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
		DrawDebugSweptSphere(World, BlockingHitPoint, End, Radius, TraceHitColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
	}
	else
	{
		// no hit means all red
		DrawDebugSweptSphere(World, Start, End, Radius, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
	}

	// draw hits
	for (int32 HitIdx = 0; HitIdx < OutHits.Num(); ++HitIdx)
	{
		FHitResult const& Hit = OutHits[HitIdx];
		::DrawDebugPoint(World, Hit.ImpactPoint, KISMET_TRACE_DEBUG_IMPACTPOINT_SIZE, (Hit.bBlockingHit ? TraceColor.ToFColor(true) : TraceHitColor.ToFColor(true)), bPersistent, LifeTime);
	}
}

void UVTraceUtils::DrawDebugSweptSphere(const UWorld* InWorld, FVector const& Start, FVector const& End,
	float Radius, FColor const& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	FVector const TraceVec = End - Start;
	float const Dist = TraceVec.Size();

	FVector const Center = Start + TraceVec * 0.5f;
	float const HalfHeight = (Dist * 0.5f) + Radius;

	FQuat const CapsuleRot = FRotationMatrix::MakeFromZ(TraceVec).ToQuat();
	DrawDebugCapsule(InWorld, Center, HalfHeight, Radius, CapsuleRot, Color, bPersistentLines, LifeTime, DepthPriority, Thickness);
}

static void DrawHalfCircle(const UWorld* InWorld, const FVector& Base, const FVector& X, const FVector& Y, const FColor& Color, float Radius, int32 NumSides, bool bPersistentLines, float LifeTime, uint8 DepthPriority, float Thickness)
{
	const float	AngleDelta = 2.0f * (float)PI / ((float)NumSides);
	FVector	LastVertex = Base + X * Radius;

	for(int32 SideIndex = 0; SideIndex < (NumSides/2); SideIndex++)
	{
		FVector	Vertex = Base + (X * FMath::Cos(AngleDelta * (SideIndex + 1)) + Y * FMath::Sin(AngleDelta * (SideIndex + 1))) * Radius;
		DrawDebugLine(InWorld, LastVertex, Vertex, Color, bPersistentLines, LifeTime, DepthPriority, Thickness);
		LastVertex = Vertex;
	}
}

void UVTraceUtils::DrawDebugCapsule(const UWorld* InWorld, FVector const& Center, float HalfHeight, float Radius,
	const FQuat& Rotation, FColor const& Color, bool bPersistentLines, float LifeTime, uint8 DepthPriority,
	float Thickness)
{
	// no debug line drawing on dedicated server
	if (GEngine->GetNetMode(InWorld) != NM_DedicatedServer)
	{
		constexpr int32 DrawCollisionSides = 16;

		const FVector Origin = Center;
		const FMatrix Axes = FQuatRotationTranslationMatrix(Rotation, FVector::ZeroVector);
		const FVector XAxis = Axes.GetScaledAxis( EAxis::X );
		const FVector YAxis = Axes.GetScaledAxis( EAxis::Y );
		const FVector ZAxis = Axes.GetScaledAxis( EAxis::Z ); 

		// Draw top and bottom circles
		const float HalfAxis = FMath::Max<float>(HalfHeight - Radius, 1.f);
		const FVector TopEnd = Origin + HalfAxis*ZAxis;
		const FVector BottomEnd = Origin - HalfAxis*ZAxis;

		DrawCircle(InWorld, TopEnd, XAxis, YAxis, Color, Radius, DrawCollisionSides, bPersistentLines, LifeTime, DepthPriority, Thickness);
		DrawCircle(InWorld, BottomEnd, XAxis, YAxis, Color, Radius, DrawCollisionSides, bPersistentLines, LifeTime, DepthPriority, Thickness);

		// Draw domed caps
		DrawHalfCircle(InWorld, TopEnd, YAxis, ZAxis, Color, Radius, DrawCollisionSides, bPersistentLines, LifeTime, DepthPriority, Thickness);
		DrawHalfCircle(InWorld, TopEnd, XAxis, ZAxis, Color, Radius, DrawCollisionSides, bPersistentLines, LifeTime, DepthPriority, Thickness);

		const FVector NegZAxis = -ZAxis;

		DrawHalfCircle(InWorld, BottomEnd, YAxis, NegZAxis, Color, Radius, DrawCollisionSides, bPersistentLines, LifeTime, DepthPriority, Thickness);
		DrawHalfCircle(InWorld, BottomEnd, XAxis, NegZAxis, Color, Radius, DrawCollisionSides, bPersistentLines, LifeTime, DepthPriority, Thickness);

		// Draw connected lines
		DrawDebugLine(InWorld, TopEnd + Radius*XAxis, BottomEnd + Radius*XAxis, Color, bPersistentLines, LifeTime, DepthPriority, Thickness);
		DrawDebugLine(InWorld, TopEnd - Radius*XAxis, BottomEnd - Radius*XAxis, Color, bPersistentLines, LifeTime, DepthPriority, Thickness);
		DrawDebugLine(InWorld, TopEnd + Radius*YAxis, BottomEnd + Radius*YAxis, Color, bPersistentLines, LifeTime, DepthPriority, Thickness);
		DrawDebugLine(InWorld, TopEnd - Radius*YAxis, BottomEnd - Radius*YAxis, Color, bPersistentLines, LifeTime, DepthPriority, Thickness);
	}
	else
	{
		UE_DRAW_SERVER_DEBUG_ON_EACH_CLIENT(DrawDebugCapsule, Center, HalfHeight, Radius, Rotation, AdjustColorForServer(Color), bPersistentLines, LifeTime, DepthPriority, Thickness);
	}
}
#endif

bool UVTraceUtils::CapsuleTraceSingle(UObject* WorldContextObject, const FVector Start, const FVector End, float Radius,
	float HalfHeight, const FQuat& Orientation, ETraceTypeQuery TraceChannel, bool bTraceComplex,
	const TArray<AActor*>& ActorsToIgnore, ETraceDebugType DrawDebugType, FHitResult& OutHit, bool bIgnoreSelf,
	FLinearColor TraceColor, FLinearColor TraceHitColor, float DrawTime, float Thickness)
{
	const ECollisionChannel CollisionChannel = UEngineTypes::ConvertToCollisionChannel(TraceChannel);

	static const FName CapsuleTraceSingleName(TEXT("CapsuleTraceSingleByChannelWithRotation"));
	const FCollisionQueryParams Params = ConfigureCollisionParams(CapsuleTraceSingleName, bTraceComplex, ActorsToIgnore, bIgnoreSelf, WorldContextObject);

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	bool const bHit = World ? World->SweepSingleByChannel(OutHit, Start, End, Orientation, CollisionChannel, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params) : false;

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceSingle(World, Start, End, Radius, HalfHeight, Orientation, DrawDebugType, bHit, OutHit, TraceColor, TraceHitColor, DrawTime, Thickness);
#endif

	return bHit;
}

bool UVTraceUtils::CapsuleTraceMulti(UObject* WorldContextObject, const FVector Start, const FVector End, float Radius,
	float HalfHeight, const FQuat& Orientation, ETraceTypeQuery TraceChannel, bool bTraceComplex,
	const TArray<AActor*>& ActorsToIgnore, ETraceDebugType DrawDebugType, TArray<FHitResult>& OutHits, bool bIgnoreSelf,
	FLinearColor TraceColor, FLinearColor TraceHitColor, float DrawTime, float Thickness)
{
	const ECollisionChannel CollisionChannel = UEngineTypes::ConvertToCollisionChannel(TraceChannel);

	static const FName CapsuleTraceMultiName(TEXT("CapsuleTraceMultiByChannelWithRotation"));
	const FCollisionQueryParams Params = ConfigureCollisionParams(CapsuleTraceMultiName, bTraceComplex, ActorsToIgnore, bIgnoreSelf, WorldContextObject);

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	bool const bHit = World ? World->SweepMultiByChannel(OutHits, Start, End, Orientation, CollisionChannel, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params) : false;

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceMulti(World, Start, End, Radius, HalfHeight, Orientation, DrawDebugType, bHit, OutHits, TraceColor, TraceHitColor, DrawTime, Thickness);
#endif

	return bHit;
}

bool UVTraceUtils::CapsuleTraceSingleForObjects(UObject* WorldContextObject, const FVector Start, const FVector End,
	float Radius, float HalfHeight, const FQuat& Orientation,
	const TArray<TEnumAsByte<EObjectTypeQuery>>& ObjectTypes, bool bTraceComplex, const TArray<AActor*>& ActorsToIgnore,
	ETraceDebugType DrawDebugType, FHitResult& OutHit, bool bIgnoreSelf, FLinearColor TraceColor,
	FLinearColor TraceHitColor, float DrawTime, float Thickness)
{
	static const FName CapsuleTraceSingleName(TEXT("CapsuleTraceSingleForObjectsWithRotation"));
	const FCollisionQueryParams Params = ConfigureCollisionParams(CapsuleTraceSingleName, bTraceComplex, ActorsToIgnore, bIgnoreSelf, WorldContextObject);

	const FCollisionObjectQueryParams ObjectParams = ConfigureCollisionObjectParams(ObjectTypes);
	if (ObjectParams.IsValid() == false)
	{
		UE_LOG(LogBlueprintUserMessages, Warning, TEXT("Invalid object types"));
		return false;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	bool const bHit = World ? World->SweepSingleByObjectType(OutHit, Start, End, Orientation, ObjectParams, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params) : false;

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceSingle(World, Start, End, Radius, HalfHeight, Orientation, DrawDebugType, bHit, OutHit, TraceColor, TraceHitColor, DrawTime, Thickness);
#endif

	return bHit;
}

bool UVTraceUtils::CapsuleTraceMultiForObjects(UObject* WorldContextObject, const FVector Start, const FVector End,
	float Radius, float HalfHeight, const FQuat& Orientation,
	const TArray<TEnumAsByte<EObjectTypeQuery>>& ObjectTypes, bool bTraceComplex, const TArray<AActor*>& ActorsToIgnore,
	ETraceDebugType DrawDebugType, TArray<FHitResult>& OutHits, bool bIgnoreSelf, FLinearColor TraceColor,
	FLinearColor TraceHitColor, float DrawTime, float Thickness)
{
	static const FName CapsuleTraceMultiName(TEXT("CapsuleTraceMultiForObjectsWithRotation"));
	const FCollisionQueryParams Params = ConfigureCollisionParams(CapsuleTraceMultiName, bTraceComplex, ActorsToIgnore, bIgnoreSelf, WorldContextObject);

	const FCollisionObjectQueryParams ObjectParams = ConfigureCollisionObjectParams(ObjectTypes);
	if (ObjectParams.IsValid() == false)
	{
		UE_LOG(LogBlueprintUserMessages, Warning, TEXT("Invalid object types"));
		return false;
	}

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	bool const bHit = World ? World->SweepMultiByObjectType(OutHits, Start, End, Orientation, ObjectParams, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params) : false;

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceMulti(World, Start, End, Radius, HalfHeight, Orientation, DrawDebugType, bHit, OutHits, TraceColor, TraceHitColor, DrawTime, Thickness);
#endif

	return bHit;
}

bool UVTraceUtils::CapsuleTraceSingleByProfile(UObject* WorldContextObject, const FVector Start, const FVector End,
	float Radius, float HalfHeight, const FQuat& Orientation, FName ProfileName, bool bTraceComplex,
	const TArray<AActor*>& ActorsToIgnore, ETraceDebugType DrawDebugType, FHitResult& OutHit, bool bIgnoreSelf,
	FLinearColor TraceColor, FLinearColor TraceHitColor, float DrawTime, float Thickness)
{
	static const FName CapsuleTraceSingleName(TEXT("CapsuleTraceSingleByProfileWithRotation"));
	const FCollisionQueryParams Params = ConfigureCollisionParams(CapsuleTraceSingleName, bTraceComplex, ActorsToIgnore, bIgnoreSelf, WorldContextObject);

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	bool const bHit = World ? World->SweepSingleByProfile(OutHit, Start, End, Orientation, ProfileName, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params) : false;

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceSingle(World, Start, End, Radius, HalfHeight, Orientation, DrawDebugType, bHit, OutHit, TraceColor, TraceHitColor, DrawTime, Thickness);
#endif

	return bHit;
}

bool UVTraceUtils::CapsuleTraceMultiByProfile(UObject* WorldContextObject, const FVector Start, const FVector End,
	float Radius, float HalfHeight, const FQuat& Orientation, FName ProfileName, bool bTraceComplex,
	const TArray<AActor*>& ActorsToIgnore, ETraceDebugType DrawDebugType, TArray<FHitResult>& OutHits, bool bIgnoreSelf,
	FLinearColor TraceColor, FLinearColor TraceHitColor, float DrawTime, float Thickness)
{
	static const FName CapsuleTraceMultiName(TEXT("CapsuleTraceMultiByProfileWithRotation"));
	const FCollisionQueryParams Params = ConfigureCollisionParams(CapsuleTraceMultiName, bTraceComplex, ActorsToIgnore, bIgnoreSelf, WorldContextObject);

	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	bool const bHit = World ? World->SweepMultiByProfile(OutHits, Start, End, Orientation, ProfileName, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params) : false;

#if ENABLE_DRAW_DEBUG
	DrawDebugCapsuleTraceMulti(World, Start, End, Radius, HalfHeight, Orientation, DrawDebugType, bHit, OutHits, TraceColor, TraceHitColor, DrawTime, Thickness);
#endif

	return bHit;
}

FCollisionQueryParams UVTraceUtils::ConfigureCollisionParams(FName TraceTag, bool bTraceComplex, const TArray<AActor*>& ActorsToIgnore, bool bIgnoreSelf, UObject* WorldContextObject)
{
	FCollisionQueryParams Params(TraceTag, SCENE_QUERY_STAT_ONLY(KismetTraceUtils), bTraceComplex);
	Params.bReturnPhysicalMaterial = true;
	Params.bReturnFaceIndex = !UPhysicsSettings::Get()->bSuppressFaceRemapTable; // Ask for face index, as long as we didn't disable globally
	Params.AddIgnoredActors(ActorsToIgnore);
	if (bIgnoreSelf)
	{
		const AActor* IgnoreActor = Cast<AActor>(WorldContextObject);
		if (IgnoreActor)
		{
			Params.AddIgnoredActor(IgnoreActor);
		}
		else
		{
			// find owner
			UObject* CurrentObject = WorldContextObject;
			while (CurrentObject)
			{
				CurrentObject = CurrentObject->GetOuter();
				IgnoreActor = Cast<AActor>(CurrentObject);
				if (IgnoreActor)
				{
					Params.AddIgnoredActor(IgnoreActor);
					break;
				}
			}
		}
	}

	return Params;
}

FCollisionObjectQueryParams UVTraceUtils::ConfigureCollisionObjectParams(const TArray<TEnumAsByte<EObjectTypeQuery> > & ObjectTypes)
{
	TArray<TEnumAsByte<ECollisionChannel>> CollisionObjectTraces;
	CollisionObjectTraces.AddUninitialized(ObjectTypes.Num());

	for (auto Iter = ObjectTypes.CreateConstIterator(); Iter; ++Iter)
	{
		CollisionObjectTraces[Iter.GetIndex()] = UEngineTypes::ConvertToCollisionChannel(*Iter);
	}

	FCollisionObjectQueryParams ObjectParams;
	for (auto Iter = CollisionObjectTraces.CreateConstIterator(); Iter; ++Iter)
	{
		const ECollisionChannel & Channel = (*Iter);
		if (FCollisionObjectQueryParams::IsValidObjectQuery(Channel))
		{
			ObjectParams.AddObjectTypesToQuery(Channel);
		}
		else
		{
			UE_LOG(LogBlueprintUserMessages, Warning, TEXT("%d isn't valid object type"), (int32)Channel);
		}
	}

	return ObjectParams;
}

#if ENABLE_DRAW_DEBUG

void UVTraceUtils::DrawDebugCapsuleTraceSingle(const UWorld* World, const FVector& Start, const FVector& End,
	float Radius, float HalfHeight, const FQuat& Orientation, ETraceDebugType DrawDebugType, bool bHit,
	const FHitResult& OutHit, FLinearColor TraceColor, FLinearColor TraceHitColor, float DrawTime, float Thickness)
{
	if (DrawDebugType != ETraceDebugType::None)
	{
		const bool bPersistent = DrawDebugType == ETraceDebugType::Persistent;
		const float LifeTime = (DrawDebugType == ETraceDebugType::ForDuration) ? DrawTime : 0.f;

		if (bHit && OutHit.bBlockingHit)
		{
			// Red up to the blocking hit, green thereafter
			::DrawDebugCapsule(World, Start, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugCapsule(World, OutHit.Location, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugLine(World, Start, OutHit.Location, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugPoint(World, OutHit.ImpactPoint, KISMET_TRACE_DEBUG_IMPACTPOINT_SIZE, TraceColor.ToFColor(true), bPersistent, LifeTime);

			::DrawDebugCapsule(World, End, HalfHeight, Radius, Orientation, TraceHitColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugLine(World, OutHit.Location, End, TraceHitColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
		}
		else
		{
			// no hit means all red
			::DrawDebugCapsule(World, Start, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugCapsule(World, End, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugLine(World, Start, End, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
		}
	}
}

void UVTraceUtils::DrawDebugCapsuleTraceMulti(const UWorld* World, const FVector& Start, const FVector& End,
	float Radius, float HalfHeight, const FQuat& Orientation, ETraceDebugType DrawDebugType, bool bHit,
	const TArray<FHitResult>& OutHits, FLinearColor TraceColor, FLinearColor TraceHitColor, float DrawTime,
	float Thickness)
{
	if (DrawDebugType != ETraceDebugType::None)
	{
		const bool bPersistent = DrawDebugType == ETraceDebugType::Persistent;
		const float LifeTime = (DrawDebugType == ETraceDebugType::ForDuration) ? DrawTime : 0.f;

		if (bHit && OutHits.Last().bBlockingHit)
		{
			// Red up to the blocking hit, green thereafter
			FVector const BlockingHitPoint = OutHits.Last().Location;
			::DrawDebugCapsule(World, Start, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugCapsule(World, BlockingHitPoint, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugLine(World, Start, BlockingHitPoint, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);

			::DrawDebugCapsule(World, End, HalfHeight, Radius, Orientation, TraceHitColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugLine(World, BlockingHitPoint, End, TraceHitColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
		}
		else
		{
			// no hit means all red
			::DrawDebugCapsule(World, Start, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugCapsule(World, End, HalfHeight, Radius, Orientation, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
			::DrawDebugLine(World, Start, End, TraceColor.ToFColor(true), bPersistent, LifeTime, 0, Thickness);
		}

		// draw hits
		for (int32 HitIdx = 0; HitIdx < OutHits.Num(); ++HitIdx)
		{
			FHitResult const& Hit = OutHits[HitIdx];
			::DrawDebugPoint(World, Hit.ImpactPoint, KISMET_TRACE_DEBUG_IMPACTPOINT_SIZE, (Hit.bBlockingHit ? TraceColor.ToFColor(true) : TraceHitColor.ToFColor(true)), bPersistent, LifeTime);
		}
	}
}
#endif // ENABLE_DRAW_DEBUG
