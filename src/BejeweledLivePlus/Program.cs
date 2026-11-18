using System;
using System.Globalization;

namespace BejeweledLivePlus;

public static class Program
{
	[STAThread]
	public static void Main()
	{
		// Content paths and TitleContainer are resolved relative to the executable.
		Environment.CurrentDirectory = AppContext.BaseDirectory;
		// Optional language override (the game ships en-US, de-DE, es-ES, fr-FR, it-IT).
		string lang = Environment.GetEnvironmentVariable("BEJEWELED_LANG");
		if (!string.IsNullOrEmpty(lang))
		{
			try
			{
				CultureInfo culture = CultureInfo.GetCultureInfo(lang);
				CultureInfo.DefaultThreadCurrentCulture = culture;
				CultureInfo.DefaultThreadCurrentUICulture = culture;
				CultureInfo.CurrentCulture = culture;
				CultureInfo.CurrentUICulture = culture;
			}
			catch (CultureNotFoundException)
			{
			}
		}
		using GameMain game = new GameMain();
		game.Run();
	}
}
