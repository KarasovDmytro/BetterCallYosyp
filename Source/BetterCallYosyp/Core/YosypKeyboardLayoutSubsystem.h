#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YosypKeyboardLayoutSubsystem.generated.h"

class IInputProcessor;

/**
 * Робить керування незалежним від розкладки клавіатури на Linux.
 *
 * На Linux Unreal визначає літерні клавіші за символом поточної розкладки, тому
 * з українською чи російською розкладкою W приходить як «ц», і WASD не працює.
 * Ця підсистема на час гри перекладає кириличні клавіші в латинські, що стоять
 * на тій самій фізичній кнопці (ЙЦУКЕН → QWERTY). Введення тексту не зачіпає:
 * змінюються лише події натискання клавіш, а не надруковані символи.
 * На Windows не потрібна (там клавіші й так фізичні), тому там не створюється.
 */
UCLASS()
class BETTERCALLYOSYP_API UYosypKeyboardLayoutSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	TSharedPtr<IInputProcessor> Processor;
};
