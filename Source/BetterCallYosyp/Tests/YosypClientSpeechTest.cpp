// Репліки клієнтів: у кожного свої фрази на торгу (Data/Clients.csv), без довгих тире.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/YosypDataLibrary.h"
#include "Orders/YosypClientTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYosypClientSpeechTest, "BetterCallYosyp.Data.ClientSpeech",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYosypClientSpeechTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Ids = UYosypDataLibrary::GetAllClientIds();
	TestTrue(TEXT("Clients table has rows"), Ids.Num() > 0);
	for (const FName Id : Ids)
	{
		const FYosypClientRow* Row = UYosypDataLibrary::FindClient(Id);
		if (!TestNotNull(*FString::Printf(TEXT("%s row"), *Id.ToString()), Row))
		{
			continue;
		}
		const TPair<const TCHAR*, const FText*> Lines[] = {
			{TEXT("ThanksSpeech"), &Row->ThanksSpeech}, {TEXT("DealSpeech"), &Row->DealSpeech},
			{TEXT("GreedySpeech"), &Row->GreedySpeech}, {TEXT("RefuseSpeech"), &Row->RefuseSpeech},
			{TEXT("WrongDrinkSpeech"), &Row->WrongDrinkSpeech}, {TEXT("BusySpeech"), &Row->BusySpeech},
			{TEXT("DrunkSpeech"), &Row->DrunkSpeech}, {TEXT("RestSpeech"), &Row->RestSpeech},
		};
		for (const TPair<const TCHAR*, const FText*>& Line : Lines)
		{
			const FString Text = Line.Value->ToString();
			if (FCString::Strcmp(Line.Key, TEXT("RestSpeech")) != 0)  // RestSpeech може бути порожнім: тоді DrunkSpeech
			{
				TestFalse(*FString::Printf(TEXT("%s has its own %s"), *Id.ToString(), Line.Key), Text.IsEmpty());
			}
			TestFalse(*FString::Printf(TEXT("%s %s has no long dash"), *Id.ToString(), Line.Key),
				Text.Contains(TEXT("—")) || Text.Contains(TEXT("–")));
		}
		// «Синку»/«внучку» каже лише старше покоління, а не студент чи маршрутник.
		if (Id == TEXT("Dimon") || Id == TEXT("Stepan") || Id == TEXT("Valera") || Id == TEXT("Kolyan"))
		{
			TestFalse(*FString::Printf(TEXT("%s does not say 'синку'"), *Id.ToString()),
				Row->ThanksSpeech.ToString().Contains(TEXT("синку")) || Row->ThanksSpeech.ToString().Contains(TEXT("внучку")));
		}
	}
	return true;
}

#endif
