#pragma once

class UButton;
class UCanvasPanel;
class UOverlay;
class UWidgetTree;

struct FT10QuitPrompt
{
	UOverlay* Panel;
	UButton* Cancel;
	UButton* Confirm;
};

FT10QuitPrompt BuildT10QuitPrompt(UWidgetTree& Tree, UCanvasPanel& Canvas);
