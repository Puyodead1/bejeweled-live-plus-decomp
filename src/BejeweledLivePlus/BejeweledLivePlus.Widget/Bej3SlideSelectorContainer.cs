namespace BejeweledLivePlus.Widget;

public class Bej3SlideSelectorContainer : Bej3WidgetBase
{
	public override void Dispose()
	{
		RemoveAllWidgets(doDelete: true, recursive: true);
	}
}
