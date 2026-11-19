using System;
using System.Collections.Generic;
using System.Globalization;
using BejeweledLivePlus.Localization;
using Microsoft.Phone.Shell;
using Microsoft.Xna.Framework;
using Microsoft.Xna.Framework.GamerServices;
using Microsoft.Xna.Framework.Graphics;
using Microsoft.Xna.Framework.Input;
using SexyFramework;
using SexyFramework.Drivers;
using SexyFramework.Drivers.App;
using SexyFramework.Misc;

namespace BejeweledLivePlus;

public class GameMain : Game
{
	public class TestData
	{
		public string str = string.Empty;
	}

	private BejeweledLivePlusApp theApp;

	private SpriteBatch mSpriteBatch;

	private Texture2D mSplash;

	private Texture2D mSplashCopyRight;

	private SpriteFont mSpriteFont;

	private bool mIsLoading = true;

	private double mElipseTime;

	private bool mInitBegin;

	public PhoneApplicationService mAppService;

	private GamerServicesComponent mGamerService;

	private DateTime preTime;

	private int mGameOffsetX;

	private int mGameOffsetY;

	private float mGameScaleRatio = 1.333f;

	private SexyAppBase.Touch mTouch = new SexyAppBase.Touch();

	private bool mIsTracking;

	private int mTouchID = -1;

	private float mTouchX;

	private float mTouchY;

	private double subTime;

	private GraphicsDeviceManager mGraphics;

	private bool mInWindowResize;

	private Microsoft.Xna.Framework.Point mWindowedSize;

	public GamerServicesComponent GamerService => mGamerService;

	public GameMain()
	{
		base.Content = new WP7ContentManager(base.Services);
		base.Content.RootDirectory = "Content";
		base.IsFixedTimeStep = true;
		// Windows Phone 7 XNA games ran at 30 updates per second; the game's timing is tuned for that.
		base.TargetElapsedTime = TimeSpan.FromTicks(333333L);
		base.IsMouseVisible = true;
		base.Window.Title = "Bejeweled Live+";
		base.Window.AllowUserResizing = true;
		theApp = new BejeweledLivePlusApp(this);
		SexyFramework.GlobalMembers.gSexyApp = theApp;
		SexyFramework.GlobalMembers.gSexyAppBase = theApp;
		GlobalMembers.gApp = theApp;
		Guide.SimulateTrialMode = false;
		Guide.SimulateTrialMode = false;
		mAppService = PhoneApplicationService.Current;
		mAppService.Activated += OnServiceActivated;
		mAppService.Deactivated += OnServiceDeactivated;
		mGamerService = new GamerServicesComponent(this);
		// Desktop port: the component runs online-service callbacks on the game thread.
		base.Components.Add(mGamerService);
		// Desktop port: pick a window size that fits the screen, keeping the phone's portrait aspect.
		mGraphics = (GraphicsDeviceManager)base.Services.GetService(typeof(IGraphicsDeviceManager));
		DisplayMode displayMode = GraphicsAdapter.DefaultAdapter.CurrentDisplayMode;
		mWindowedSize = DesktopScreen.GetInitialWindowSize(displayMode.Width, displayMode.Height);
		DesktopScreen.Update(mWindowedSize.X, mWindowedSize.Y);
		mGraphics.IsFullScreen = false;
		mGraphics.HardwareModeSwitch = false;
		mGraphics.PreferredBackBufferWidth = mWindowedSize.X;
		mGraphics.PreferredBackBufferHeight = mWindowedSize.Y;
		base.Window.ClientSizeChanged += OnWindowClientSizeChanged;
		HookDesktopInput();
	}

	private void OnWindowClientSizeChanged(object sender, EventArgs e)
	{
		if (mInWindowResize)
		{
			return;
		}
		Rectangle clientBounds = base.Window.ClientBounds;
		if (clientBounds.Width <= 0 || clientBounds.Height <= 0)
		{
			return;
		}
		mInWindowResize = true;
		try
		{
			if (!mGraphics.IsFullScreen)
			{
				mWindowedSize = new Microsoft.Xna.Framework.Point(clientBounds.Width, clientBounds.Height);
			}
			mGraphics.PreferredBackBufferWidth = clientBounds.Width;
			mGraphics.PreferredBackBufferHeight = clientBounds.Height;
			mGraphics.ApplyChanges();
			DesktopScreen.Update(clientBounds.Width, clientBounds.Height);
		}
		finally
		{
			mInWindowResize = false;
		}
	}

	private void ToggleFullScreen()
	{
		mInWindowResize = true;
		try
		{
			if (mGraphics.IsFullScreen)
			{
				mGraphics.IsFullScreen = false;
				mGraphics.PreferredBackBufferWidth = mWindowedSize.X;
				mGraphics.PreferredBackBufferHeight = mWindowedSize.Y;
			}
			else
			{
				DisplayMode displayMode = GraphicsAdapter.DefaultAdapter.CurrentDisplayMode;
				mGraphics.IsFullScreen = true;
				mGraphics.PreferredBackBufferWidth = displayMode.Width;
				mGraphics.PreferredBackBufferHeight = displayMode.Height;
			}
			mGraphics.ApplyChanges();
		}
		finally
		{
			mInWindowResize = false;
		}
	}

	protected override void Initialize()
	{
		base.Initialize();
		Strings.Culture = CultureInfo.CurrentCulture;
		mSpriteBatch = new SpriteBatch(base.GraphicsDevice);
		mSplash = base.Content.Load<Texture2D>("Default-Landscape");
		mSplashCopyRight = base.Content.Load<Texture2D>("copyright/" + Strings.Legal);
		mSpriteFont = base.Content.Load<SpriteFont>("Arial_20");
		preTime = DateTime.Now;
	}

	protected override void LoadContent()
	{
	}

	protected override void UnloadContent()
	{
	}

	protected override void Update(GameTime gameTime)
	{
		if (theApp.WantExit)
		{
			Exit();
		}
		try
		{
			if (!Guide.IsVisible)
			{
				base.Update(gameTime);
			}
		}
		catch (GameUpdateRequiredException ex)
		{
			theApp.HandleGameUpdateRequired(ex);
		}
		try
		{
			UpdateInput(gameTime);
		}
		catch (GameUpdateRequiredException ex2)
		{
			theApp.HandleGameUpdateRequired(ex2);
		}
		try
		{
			if (Guide.IsVisible)
			{
				return;
			}
		}
		catch (Exception)
		{
		}
		if (!mIsLoading)
		{
			try
			{
				theApp.Update(gameTime.ElapsedGameTime.Seconds);
				return;
			}
			catch (GameUpdateRequiredException ex4)
			{
				theApp.HandleGameUpdateRequired(ex4);
				return;
			}
		}
		mElipseTime += gameTime.ElapsedGameTime.TotalSeconds;
		if (!mInitBegin)
		{
			GC.Collect();
			theApp.ReadFromRegistry();
			theApp.Init();
			theApp.Start();
			mInitBegin = true;
		}
		else if (mElipseTime >= 3.0)
		{
			mIsLoading = false;
			DateTime now = DateTime.Now;
			_ = now - preTime;
		}
	}

	protected override void Draw(GameTime gameTime)
	{
		PresentationParameters presentationParameters = base.GraphicsDevice.PresentationParameters;
		DesktopScreen.Update(presentationParameters.BackBufferWidth, presentationParameters.BackBufferHeight);
		base.GraphicsDevice.SetRenderTarget(null);
		base.GraphicsDevice.Viewport = new Viewport(0, 0, presentationParameters.BackBufferWidth, presentationParameters.BackBufferHeight);
		base.GraphicsDevice.Clear(Color.Black);
		if (mIsLoading)
		{
			mSpriteBatch.Begin(SpriteSortMode.Deferred, null, null, null, null, null, DesktopScreen.PhoneToWindowMatrix);
			mSpriteBatch.Draw(mSplash, new Rectangle(0, 0, 480, 800), Color.White);
			mSpriteBatch.Draw(mSplashCopyRight, new Rectangle(0, 736, 480, 64), Color.White);
			mSpriteBatch.End();
		}
		else
		{
			if (mSplash != null)
			{
				mSplash.Dispose();
				mSplash = null;
				mSplashCopyRight.Dispose();
				mSplashCopyRight = null;
			}
			// The renderer only re-applies its viewport when the render target changes, so start
			// each frame with the letterboxed phone-screen viewport (the window may have been resized).
			base.GraphicsDevice.Viewport = new Viewport(DesktopScreen.GameRect);
			theApp.Draw(0);
		}
		MaybeScreenshot();
		base.Draw(gameTime);
	}

	// Debug aid: BJ_SCREENSHOT=<file.png> with BJ_SCREENSHOT_UPDATE=a,b,... saves <file>-<n>.png at those app updates
	// (ReplayHooks.AppUpdate); BJ_EXIT_AFTER_SCREENSHOT=1 exits after the last one.
	private static readonly string sShotPath = Environment.GetEnvironmentVariable("BJ_SCREENSHOT");

	private static readonly List<int> sShotUpdates = ParseShotUpdates(Environment.GetEnvironmentVariable("BJ_SCREENSHOT_UPDATE"));

	private int mShotsTaken;

	private static List<int> ParseShotUpdates(string s)
	{
		List<int> list = new List<int>();
		if (!string.IsNullOrEmpty(s))
		{
			foreach (string item in s.Split(',', StringSplitOptions.RemoveEmptyEntries))
			{
				list.Add(int.Parse(item, CultureInfo.InvariantCulture));
			}
		}
		return list;
	}

	private void MaybeScreenshot()
	{
		if (string.IsNullOrEmpty(sShotPath) || mShotsTaken >= sShotUpdates.Count || ReplayHooks.AppUpdate < sShotUpdates[mShotsTaken])
		{
			return;
		}
		int n = sShotUpdates[mShotsTaken++];
		PresentationParameters pp = base.GraphicsDevice.PresentationParameters;
		Color[] data = new Color[pp.BackBufferWidth * pp.BackBufferHeight];
		base.GraphicsDevice.GetBackBufferData(data);
		using (Texture2D tex = new Texture2D(base.GraphicsDevice, pp.BackBufferWidth, pp.BackBufferHeight))
		{
			tex.SetData(data);
			string file = System.IO.Path.ChangeExtension(sShotPath, null) + "-" + n + ".png";
			using System.IO.FileStream fs = System.IO.File.Create(file);
			tex.SaveAsPng(fs, pp.BackBufferWidth, pp.BackBufferHeight);
		}
		if (mShotsTaken >= sShotUpdates.Count && Environment.GetEnvironmentVariable("BJ_EXIT_AFTER_SCREENSHOT") == "1")
		{
			Environment.Exit(0);
		}
	}

	protected override void OnActivated(object sender, EventArgs args)
	{
		if (sKeepActive)
		{
			return;
		}
		theApp.OnActivated();
		base.OnActivated(sender, args);
	}

	// Debug aid: BJ_KEEP_ACTIVE=1 ignores focus changes, so scripted runs don't pause in the background.
	private static readonly bool sKeepActive = Environment.GetEnvironmentVariable("BJ_KEEP_ACTIVE") == "1";

	protected override void OnDeactivated(object sender, EventArgs args)
	{
		if (sKeepActive)
		{
			return;
		}
		if (mIsLoading)
		{
			mElipseTime -= 2.0;
		}
		theApp.OnDeactivated();
		base.OnDeactivated(sender, args);
	}

	protected override void OnExiting(object sender, ExitingEventArgs args)
	{
		if (theApp.IsLoadingCompleted())
		{
			theApp.OnExiting();
			theApp.RegistrySave();
		}
	}

	protected void OnServiceActivated(object sender, EventArgs args)
	{
		theApp.OnServiceActivated();
	}

	protected void OnServiceDeactivated(object sender, EventArgs args)
	{
		theApp.OnServiceDeactivated();
	}

	private struct PointerEvent
	{
		public bool Down;

		public int X;

		public int Y;
	}

	// Desktop port: input arrives as window events and is queued, so clicks or key taps that are
	// shorter than one 30 Hz game tick are never lost.
	private readonly Queue<PointerEvent> mPointerEvents = new Queue<PointerEvent>();

	private volatile bool mBackRequested;

	private volatile bool mFullScreenRequested;

	private void HookDesktopInput()
	{
		System.Windows.Forms.Control control = System.Windows.Forms.Control.FromHandle(base.Window.Handle);
		if (control != null)
		{
			control.MouseDown += delegate(object sender, System.Windows.Forms.MouseEventArgs e)
			{
				if (e.Button == System.Windows.Forms.MouseButtons.Left)
				{
					lock (mPointerEvents)
					{
						mPointerEvents.Enqueue(new PointerEvent { Down = true, X = e.X, Y = e.Y });
					}
				}
			};
			control.MouseUp += delegate(object sender, System.Windows.Forms.MouseEventArgs e)
			{
				if (e.Button == System.Windows.Forms.MouseButtons.Left)
				{
					lock (mPointerEvents)
					{
						mPointerEvents.Enqueue(new PointerEvent { Down = false, X = e.X, Y = e.Y });
					}
				}
			};
		}
		base.Window.KeyDown += delegate(object sender, InputKeyEventArgs e)
		{
			KeyboardState state = Keyboard.GetState();
			bool flag = state.IsKeyDown(Keys.LeftAlt) || state.IsKeyDown(Keys.RightAlt);
			if (e.Key == Keys.F11 || (e.Key == Keys.Enter && flag))
			{
				mFullScreenRequested = true;
			}
			else if (e.Key == Keys.Escape || e.Key == Keys.Back)
			{
				mBackRequested = true;
			}
		};
	}

	private void UpdateInput(GameTime gameTime)
	{
		ReplayHooks.OnAppUpdate();
		if (mFullScreenRequested)
		{
			mFullScreenRequested = false;
			ToggleFullScreen();
		}
		// The phone's hardware Back button maps to Escape / Backspace (or a gamepad's Back button).
		bool flag = GamePad.GetState(PlayerIndex.One).Buttons.Back == ButtonState.Pressed || mBackRequested;
		mBackRequested = false;
		subTime += gameTime.ElapsedGameTime.TotalSeconds;
		if (flag)
		{
			if (subTime > 0.4000000059604645)
			{
				subTime = 0.0;
				if (mIsLoading)
				{
					Exit();
				}
				else
				{
					theApp.OnHardwardBackButtonPressed();
				}
			}
			else
			{
				flag = false;
			}
		}
		theApp.GetTouchInputOffset(ref mGameOffsetX, ref mGameOffsetY);
		if (ReplayHooks.Active)
		{
			// Scripted touches (ReplayHooks.cs) replace the mouse.
			lock (mPointerEvents)
			{
				mPointerEvents.Clear();
			}
			ReplayHooks.Poll(SendReplayTouch);
			return;
		}
		// Desktop port: the left mouse button acts as the single touch point the game tracks.
		bool began = false;
		while (true)
		{
			PointerEvent ev;
			lock (mPointerEvents)
			{
				if (mPointerEvents.Count == 0)
				{
					break;
				}
				ev = mPointerEvents.Dequeue();
			}
			if (ev.Down)
			{
				if (!mIsTracking && IsInsideGame(ev.X, ev.Y))
				{
					mIsTracking = true;
					began = true;
					SendTouch(ev.X, ev.Y, _TouchPhase.TOUCH_BEGAN);
				}
			}
			else if (mIsTracking)
			{
				mIsTracking = false;
				began = false;
				SendTouch(ev.X, ev.Y, _TouchPhase.TOUCH_ENDED);
			}
		}
		if (mIsTracking && !began)
		{
			MouseState mouse = Mouse.GetState();
			SendTouch(mouse.X, mouse.Y, _TouchPhase.TOUCH_MOVED);
		}
	}

	private void SendTouch(int windowX, int windowY, _TouchPhase phase)
	{
		Vector2 vector = DesktopScreen.WindowToPhone(windowX, windowY);
		if (sDebugInput)
		{
			Console.Error.WriteLine("[input] " + phase.ToString() + " window=(" + windowX + "," + windowY + ") phone=(" + (int)vector.X + "," + (int)vector.Y + ") gameRect=" + DesktopScreen.GameRect.ToString() + " backbuffer=" + DesktopScreen.BackBufferWidth + "x" + DesktopScreen.BackBufferHeight);
		}
		SendPhoneTouch(vector.X, vector.Y, (int)phase, DateTime.Now.TimeOfDay.TotalMilliseconds);
	}

	private void SendReplayTouch(float x, float y, int phaseValue, double timeMs, bool game)
	{
		if (game)
		{
			DeliverTouch(x, y, phaseValue, timeMs);
		}
		else
		{
			SendPhoneTouch(x, y, phaseValue, timeMs);
		}
	}

	private void SendPhoneTouch(float phoneX, float phoneY, int phaseValue, double timeMs)
	{
		mTouchX = phoneX;
		mTouchY = phoneY;
		float num = (mTouchX - (float)mGameOffsetX) * mGameScaleRatio;
		float num2 = (mTouchY - (float)mGameOffsetY) * mGameScaleRatio;
		DeliverTouch(num, num2, phaseValue, timeMs);
	}

	private void DeliverTouch(float num, float num2, int phaseValue, double timeMs)
	{
		_TouchPhase phase = (_TouchPhase)phaseValue;
		mTouch.SetTouchInfo(new SexyFramework.Misc.Point((int)num, (int)num2), phase, timeMs);
		switch (phase)
		{
		case _TouchPhase.TOUCH_BEGAN:
			theApp.TouchBegan(mTouch);
			break;
		case _TouchPhase.TOUCH_MOVED:
			theApp.TouchMoved(mTouch);
			break;
		default:
			theApp.TouchEnded(mTouch);
			break;
		}
	}

	private static readonly bool sDebugInput = Environment.GetEnvironmentVariable("BEJEWELED_DEBUG_INPUT") == "1";

	private static bool IsInsideGame(int x, int y)
	{
		return DesktopScreen.GameRect.Contains(x, y);
	}
}
