#include "Core/YosypKeyboardLayoutSubsystem.h"

#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"

namespace
{
	struct FLatinKey
	{
		FKey Key;
		uint32 Char = 0;
	};

	/** Кириличний символ → латинська клавіша на тій самій кнопці (розкладки ua і ru). */
	const TMap<uint32, FLatinKey>& GetCyrillicToLatinMap()
	{
		static const TMap<uint32, FLatinKey> Map = []
		{
			struct FEntry { const TCHAR* Cyrillic; FKey Key; uint32 Latin; };
			const FEntry Entries[] = {
				{ TEXT("йЙ"), EKeys::Q, 'q' }, { TEXT("цЦ"), EKeys::W, 'w' }, { TEXT("уУ"), EKeys::E, 'e' },
				{ TEXT("кК"), EKeys::R, 'r' }, { TEXT("еЕ"), EKeys::T, 't' }, { TEXT("нН"), EKeys::Y, 'y' },
				{ TEXT("гГ"), EKeys::U, 'u' }, { TEXT("шШ"), EKeys::I, 'i' }, { TEXT("щЩ"), EKeys::O, 'o' },
				{ TEXT("зЗ"), EKeys::P, 'p' }, { TEXT("хХ"), EKeys::LeftBracket, '[' },
				{ TEXT("їЇъЪ"), EKeys::RightBracket, ']' },
				{ TEXT("фФ"), EKeys::A, 'a' }, { TEXT("іІыЫ"), EKeys::S, 's' }, { TEXT("вВ"), EKeys::D, 'd' },
				{ TEXT("аА"), EKeys::F, 'f' }, { TEXT("пП"), EKeys::G, 'g' }, { TEXT("рР"), EKeys::H, 'h' },
				{ TEXT("оО"), EKeys::J, 'j' }, { TEXT("лЛ"), EKeys::K, 'k' }, { TEXT("дД"), EKeys::L, 'l' },
				{ TEXT("жЖ"), EKeys::Semicolon, ';' }, { TEXT("єЄэЭ"), EKeys::Apostrophe, '\'' },
				{ TEXT("яЯ"), EKeys::Z, 'z' }, { TEXT("чЧ"), EKeys::X, 'x' }, { TEXT("сС"), EKeys::C, 'c' },
				{ TEXT("мМ"), EKeys::V, 'v' }, { TEXT("иИ"), EKeys::B, 'b' }, { TEXT("тТ"), EKeys::N, 'n' },
				{ TEXT("ьЬ"), EKeys::M, 'm' }, { TEXT("бБ"), EKeys::Comma, ',' }, { TEXT("юЮ"), EKeys::Period, '.' },
				{ TEXT("ёЁ"), EKeys::Tilde, '`' },
			};

			TMap<uint32, FLatinKey> Result;
			for (const FEntry& Entry : Entries)
			{
				for (const TCHAR* Ch = Entry.Cyrillic; *Ch; ++Ch)
				{
					Result.Add(static_cast<uint32>(*Ch), FLatinKey{ Entry.Key, Entry.Latin });
				}
			}
			return Result;
		}();
		return Map;
	}

	class FCyrillicLayoutInputProcessor : public IInputProcessor
	{
	public:
		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
		{
			const FLatinKey* Latin = Find(InKeyEvent);
			if (!Latin)
			{
				return false;
			}
			SlateApp.ProcessKeyDownEvent(Remap(InKeyEvent, *Latin));
			return true; // кириличну подію поглинаємо, далі йде лише латинська
		}

		virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
		{
			const FLatinKey* Latin = Find(InKeyEvent);
			if (!Latin)
			{
				return false;
			}
			SlateApp.ProcessKeyUpEvent(Remap(InKeyEvent, *Latin));
			return true; // кириличну подію поглинаємо, далі йде лише латинська
		}

		virtual const TCHAR* GetDebugName() const override { return TEXT("YosypCyrillicLayout"); }

	private:
		static const FLatinKey* Find(const FKeyEvent& Event)
		{
			// На Linux код клавіші — це символ розкладки; для кирилиці він збігається з CharCode.
			const uint32 Code = Event.GetCharacter() ? Event.GetCharacter() : Event.GetKeyCode();
			return GetCyrillicToLatinMap().Find(Code);
		}

		static FKeyEvent Remap(const FKeyEvent& Event, const FLatinKey& Latin)
		{
			// Повторно в цей процесор подія не потрапить: латинського символу немає в таблиці.
			return FKeyEvent(Latin.Key, Event.GetModifierKeys(), Event.GetInputDeviceId(), Event.IsRepeat(),
				Latin.Char, Latin.Char, Event.GetUserIndex());
		}
	};
}

bool UYosypKeyboardLayoutSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return PLATFORM_LINUX && FSlateApplication::IsInitialized();
}

void UYosypKeyboardLayoutSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Processor = MakeShared<FCyrillicLayoutInputProcessor>();
	// Індекс 0: обробляємо раніше за інші процесори, щоб усі бачили вже латинську клавішу.
	FSlateApplication::Get().RegisterInputPreProcessor(Processor, 0);
}

void UYosypKeyboardLayoutSubsystem::Deinitialize()
{
	if (Processor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Processor);
	}
	Processor.Reset();

	Super::Deinitialize();
}
