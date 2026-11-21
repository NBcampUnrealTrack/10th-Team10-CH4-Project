#pragma once

#include "Blueprint/WidgetTree.h"
#include "Components/EditableText.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"

namespace T10UIFont
{
	inline FSlateFontInfo Apply(FSlateFontInfo Font)
	{
		static TWeakObjectPtr<UFont> CachedFont;
		if (!CachedFont.IsValid())
		{
			CachedFont = LoadObject<UFont>(nullptr,
				TEXT("/Game/Team10/UI/Asset_Font/미원Miwon_Font.미원Miwon_Font"));
		}
		if (const UFont* Miwon = CachedFont.Get())
		{
			Font.FontObject = Miwon;
			Font.TypefaceFontName = NAME_None;
		}
		return Font;
	}

	inline FSlateFontInfo Make(int32 Size)
	{
		return Apply(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size));
	}

	inline void ApplyToWidgetTree(UWidgetTree* Tree)
	{
		if (Tree)
		{
			Tree->ForEachWidgetAndDescendants([](UWidget* Widget)
			{
				if (UTextBlock* Text = Cast<UTextBlock>(Widget))
				{
					Text->SetFont(Apply(Text->GetFont()));
				}
				else if (UEditableText* Editable = Cast<UEditableText>(Widget))
				{
					Editable->SetFont(Apply(Editable->GetFont()));
				}
			});
		}
	}
}
