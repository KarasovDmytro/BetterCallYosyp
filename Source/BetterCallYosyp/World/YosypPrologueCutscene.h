#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YosypPrologueCutscene.generated.h"

class UCameraComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Живі кадри під картками виселення (пролог, F-08): хата батьків, мама й тато на ґанку, двері зачиняються,
 * мішки цукру й подушка, а наостанок — халупа на карті. Карта хати батьків не містить: UYosypPrologueSubsystem
 * ставить цього актора далеко за селом (Location) на час карток і прибирає після них.
 *
 * Мама й тато — записи Characters у Yosyp Art з ключами Cutscene.Mama / Cutscene.Tato; поки їх немає,
 * у кадрі стоять баба Параска (Vendor.Paraska) і Колян (Client.Kolyan).
 */
UCLASS()
class BETTERCALLYOSYP_API AYosypPrologueCutscene : public AActor
{
	GENERATED_BODY()

public:
	AYosypPrologueCutscene();

	/** Де стоїть декорація: далеко за селом, за туманом. */
	static FVector GetStageLocation() { return FVector(-40000.f, -40000.f, 0.f); }
	/** Фасад хати — до сонця (ранкове світло з заходу карти). */
	static FRotator GetStageRotation() { return FRotator(0.f, 180.f, 0.f); }

	/** Показати кадр картки 0..3: розставити декорацію й почати рух камери. */
	void ShowCard(int32 Card);
	int32 GetCard() const { return Card; }

	UCameraComponent* GetCamera() const { return Camera; }
	bool AreParentsVisible() const;
	bool IsDoorClosed() const;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<UStaticMeshComponent> House;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<UStaticMeshComponent> Door;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<UStaticMeshComponent> SugarA;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<UStaticMeshComponent> SugarB;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<UStaticMeshComponent> Pillow;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<USkeletalMeshComponent> Mama;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<USkeletalMeshComponent> Tato;

	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<UCameraComponent> Camera;

	/** Підсвітка ґанку: під дашком батьки інакше в тіні. Без тіней, лише для кадрів біля хати. */
	UPROPERTY(VisibleAnywhere, Category = "Cutscene")
	TObjectPtr<UPointLightComponent> PorchLight;

	UPROPERTY(EditDefaultsOnly, Category = "Cutscene")
	TSoftObjectPtr<UStaticMesh> HouseMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Cutscene")
	TSoftObjectPtr<UStaticMesh> DoorMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Cutscene")
	TSoftObjectPtr<UStaticMesh> SugarMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Cutscene")
	TSoftObjectPtr<UStaticMesh> PillowMesh;

	/** Відчинені двері (yaw навколо петлі; зачинені — 0). */
	UPROPERTY(EditDefaultsOnly, Category = "Cutscene")
	float DoorOpenYaw = 95.f;

	/** За скільки секунд двері зачиняються на картці 3. */
	UPROPERTY(EditDefaultsOnly, Category = "Cutscene")
	float DoorSlamSeconds = 0.35f;

	/** Тривалість руху камери в кадрі (далі камера стоїть). */
	UPROPERTY(EditDefaultsOnly, Category = "Cutscene")
	float ShotSeconds = 7.f;

private:
	struct FShot
	{
		FVector From;
		FVector To;
		FVector LookFrom;
		FVector LookTo;
		bool bWorld = false; // координати світу (халупа на карті), інакше — відносно хати
	};

	static FShot GetShot(int32 InCard);
	void SetupCharacter(USkeletalMeshComponent* Mesh, std::initializer_list<FName> Keys, const TCHAR* BodyTexture, const TCHAR* HairTexture);
	void PlayCharacterAnim(USkeletalMeshComponent* Mesh, std::initializer_list<FName> Keys, bool bAngry);
	void PlaceOnPorch(UStaticMeshComponent* Prop, const FVector& Spot, float Yaw);
	void UpdateCamera();

	int32 Card = INDEX_NONE;
	float CardTime = 0.f;
	float DoorFromYaw = 0.f;
	float DoorToYaw = 0.f;
};
