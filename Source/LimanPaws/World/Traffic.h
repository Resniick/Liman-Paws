#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Traffic.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** One kind of vehicle, and how often it is seen. */
USTRUCT()
struct FTrafficKind
{
	GENERATED_BODY()

	/** Its nose along X, standing on the ground at its origin. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	TObjectPtr<UStaticMesh> Mesh;

	/** Out of all of them together. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	float Share = 1.f;

	/** How fast its driver likes to go, in cm/s. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	float Speed = 1300.f;

	/** Heavy and slow ones stay in the right lane. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	bool bOvertakes = true;

	/** One of these is picked for each. None: as the mesh is. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	TArray<FLinearColor> Colors;
};

/**
 * Everyone else on the road. They drive round and round: the end of the route leads to its beginning. They keep their
 * distance, overtake, and stop for cats.
 */
UCLASS()
class LIMANPAWS_API ATraffic : public AActor
{
	GENERATED_BODY()

public:
	ATraffic();

	/** The middle of the road, in the world. From Begin to End is one round. What lies before and after looks the same as the other end. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	TArray<FVector> Route; // cm

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 Begin = 0;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 End = 0;

	/** From the middle of the road to the middle of the left and the right lane, in cm. They drive on the right. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	FVector2D Lanes = FVector2D(250.f, 590.f);

	UPROPERTY(EditAnywhere, Category = "Traffic")
	TArray<FTrafficKind> Kinds;

	/** How many there are, in both directions together. */
	UPROPERTY(EditAnywhere, Category = "Traffic")
	int32 Count = 84;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	TObjectPtr<USoundBase> Hum;

	UPROPERTY(EditAnywhere, Category = "Traffic")
	TObjectPtr<USoundBase> Horn;

	struct FVehicle
	{
		UStaticMeshComponent* Body = nullptr;
		float At = 0.f;       // cm along the round, of its middle
		float Half = 200.f;   // cm from its middle to either end
		float Wide = 90.f;    // cm from its middle to either side
		float Speed = 0.f;    // cm/s
		float Likes = 1300.f; // cm/s
		float Aside = 0.f;    // cm to the right of the middle of the road, as it drives
		int32 Way = 1;        // 1 from the beginning of the route to its end, -1 back
		int32 Lane = 1;       // 0 is the left one, 1 the right one
		bool bOvertakes = true;
		float Thinks = 0.f;   // seconds until it considers changing lanes again
		float Stood = 0.f;    // seconds it has stood behind someone who is no traffic
	};

	const TArray<FVehicle>& GetVehicles() const { return Vehicles; }

	/** How long one round is, in cm. */
	float GetRound() const { return Round; }

	/** Puts all of them where they are seen from, which is the nearer of the two places that are the same. */
	void Show();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	/** Someone on the road who is no traffic: a cat, or a car that someone else drives. */
	struct FOther
	{
		float At = 0.f;
		float Aside = 0.f; // cm to the right of the middle of the road, towards its end
		float Half = 20.f;
		float Wide = 20.f;
		float Speed = 0.f; // cm/s towards the end of the route
	};

	/** A place on the route, so many cm along the round, which may be a little before its beginning or past its end. */
	FVector PointAt(float Distance) const;

	/** From one place on the round ahead to another, going one way. */
	float Ahead(float From, float To, int32 Way) const;

	void FindOthers();

	/** How fast this one can go for what is in front of it in a lane, and how much room there is. */
	float Allowed(const FVehicle& One, int32 Lane, float& OutRoom, bool& bOutOther) const;

	/** Whether it can move over without getting in anyone's way. */
	bool IsFree(const FVehicle& One, int32 Lane) const;

	void Listen(float DeltaSeconds);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bodies;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> Hearing;

	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> Hums;

	TArray<int32> Heard; // which vehicle each hum belongs to
	TArray<FVehicle> Vehicles;
	TArray<FOther> Others;
	TArray<float> Far; // cm along the round to each point of the route
	float Round = 0.f; // cm
	float SinceHorn = 100.f;
};
