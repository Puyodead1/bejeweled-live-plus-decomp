// Parity aid for phase 4 of the C++ port (docs/cpp-port/PLAN.md): makes a game reproducible and records its state, so
// the C# build and the C++ build can be compared tick by tick. cpp/generated/game/ReplayHooks.cpp is the C++ twin; keep
// the two in step, down to the order of floating-point operations.
//
//   BJ_SEED=<n>          each NewGame seeds the board RNG and both global RNGs with n, so the boards are the same.
//   BJ_REPLAY=<when>:<x>,<y>[><x2>,<y2>];...
//                        scripted touches in phone coordinates (480x800); real mouse input is ignored while it is set.
//                        <when> is a board tick (Board updates since the last NewGame), or m<n>: an app update counted
//                        from start, for menus before the first game. The finger goes down at <when>, moves in a straight
//                        line and lifts 12 board ticks (or 6 app updates) later.
//   BJ_AUTOPLAY=<n>      after the scripted touches, make up to n moves: whenever the board is still and playable, drag
//                        the move the hint finder (Board.FindMove) gives, cycling through its first four. Tutorial tips
//                        are marked as seen at NewGame, since they block play.
//   BJ_AUTOPLAY_GAME=<n> as BJ_AUTOPLAY, but n moves in each game (the count restarts at every NewGame).
//   BJ_STATE_LOG=<file>  one line per board tick: the tick, the score, then each cell's piece id, color, flags and
//                        position (float bits in hex, so the comparison is exact).
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using SexyFramework;

namespace BejeweledLivePlus;

public static class ReplayHooks
{
	public const int TOUCH_BEGAN = 0;

	public const int TOUCH_MOVED = 1;

	public const int TOUCH_ENDED = 3;  // _TouchPhase values

	private struct TouchEvent
	{
		public bool Menu;

		public int When;

		public float X;

		public float Y;

		public float X2;

		public float Y2;

		public bool Game;  // coordinates are in the app's touch space rather than phone coordinates
	}

	public static readonly uint Seed = ParseSeed(Environment.GetEnvironmentVariable("BJ_SEED"));

	private static readonly List<TouchEvent> sEvents = ParseEvents(Environment.GetEnvironmentVariable("BJ_REPLAY"));

	private static readonly StreamWriter sLog = OpenLog(Environment.GetEnvironmentVariable("BJ_STATE_LOG"));

	private static int sAutoplayLeft = (int)ParseSeed(Environment.GetEnvironmentVariable("BJ_AUTOPLAY"));

	private static readonly int sAutoplayPerGame = (int)ParseSeed(Environment.GetEnvironmentVariable("BJ_AUTOPLAY_GAME"));

	private static int sAutoplayMoves;

	private static int sAutoplayNextTick;

	private static TouchEvent sCur;

	public static int BoardTick = -1;

	private static int sAppUpdate;

	// App updates since start (GameMain.Update calls).
	public static int AppUpdate => sAppUpdate;

	private static int sNext;

	private static bool sActive;

	private static int sStart;

	public static bool Active => sEvents.Count > 0 || sAutoplayLeft > 0 || sAutoplayPerGame > 0;

	public static void OnNewGame(Board board)
	{
		BoardTick = 0;
		sAutoplayNextTick = 0;
		if (sAutoplayPerGame > 0)
		{
			sAutoplayLeft = sAutoplayPerGame;
		}
		if (sAutoplayLeft > 0 && GlobalMembers.gApp.mProfile != null)
		{
			// Tutorial tips stop play until dismissed; autoplay has them all marked as seen.
			GlobalMembers.gApp.mProfile.mTutorialFlags = ulong.MaxValue;
		}
		if (Seed != 0)
		{
			board.mRand.SRand(Seed);
			BejeweledLivePlus.Misc.Common.SRand(Seed);
			global::SexyFramework.Common.SRand(Seed);
		}
		sLog?.WriteLine("newgame " + board.GetType().Name);
	}

	public static void OnBoardUpdate(Board board)
	{
		if (BoardTick < 0)
		{
			return;
		}
		if (sLog != null)
		{
			StringBuilder sb = new StringBuilder(1200);
			sb.Append(BoardTick.ToString(CultureInfo.InvariantCulture));
			sb.Append(' ');
			sb.Append(board.mPoints.ToString(CultureInfo.InvariantCulture));
			for (int i = 0; i < 8; i++)
			{
				for (int j = 0; j < 8; j++)
				{
					Piece p = board.mBoard[i, j];
					if (p == null)
					{
						sb.Append(" -");
						continue;
					}
					sb.Append(' ').Append(p.mId.ToString(CultureInfo.InvariantCulture));
					sb.Append(':').Append(p.mColor.ToString(CultureInfo.InvariantCulture));
					sb.Append(':').Append(p.mFlags.ToString(CultureInfo.InvariantCulture));
					sb.Append(':').Append(BitConverter.SingleToInt32Bits(p.mX).ToString("x8", CultureInfo.InvariantCulture));
					sb.Append(':').Append(BitConverter.SingleToInt32Bits(p.mY).ToString("x8", CultureInfo.InvariantCulture));
				}
			}
			sLog.WriteLine(sb.ToString());
		}
		BoardTick++;
	}

	// Called once per app update, first thing.
	public static void OnAppUpdate()
	{
		sAppUpdate++;
	}

	// Called once per app update, before the app updates. send(x, y, phase, timeMs, game) delivers a touch, in phone
	// coordinates or, when game is set, in the app's touch space.
	public static void Poll(Action<float, float, int, double, bool> send)
	{
		double ms = sAppUpdate * 33.0;
		if (!sActive)
		{
			// A scripted touch that is due goes first; until then autoplay may move.
			bool due = false;
			if (sNext < sEvents.Count)
			{
				TouchEvent n = sEvents[sNext];
				int now = n.Menu ? sAppUpdate : BoardTick;
				due = now >= 0 && now >= n.When;
			}
			if (due)
			{
				sCur = sEvents[sNext++];
			}
			else if (!NextAutoplayMove())
			{
				return;
			}
			sActive = true;
			sStart = sCur.Menu ? sAppUpdate : BoardTick;
			send(sCur.X, sCur.Y, TOUCH_BEGAN, ms, sCur.Game);
			return;
		}
		int cur = sCur.Menu ? sAppUpdate : BoardTick;
		int len = sCur.Menu ? 6 : 12;
		int elapsed = cur - sStart;
		float t = (elapsed >= len) ? 1f : ((float)elapsed / (float)len);
		float x = sCur.X + (sCur.X2 - sCur.X) * t;
		float y = sCur.Y + (sCur.Y2 - sCur.Y) * t;
		if (elapsed >= len)
		{
			send(x, y, TOUCH_ENDED, ms, sCur.Game);
			sActive = false;
			sAutoplayNextTick = BoardTick + 20;
		}
		else
		{
			send(x, y, TOUCH_MOVED, ms, sCur.Game);
		}
	}

	private static bool NextAutoplayMove()
	{
		if (sAutoplayLeft <= 0 || BoardTick < 0 || BoardTick < sAutoplayNextTick)
		{
			return false;
		}
		Board b = GlobalMembers.gApp.mBoard;
		if (b == null || !b.IsBoardStill() || !b.CanPlay() || b.IsGameSuspended())
		{
			return false;
		}
		int[] c = new int[4];
		if (!b.FindMove(c, sAutoplayMoves % 4, horz: true, vert: true) && !b.FindMove(c, 0, horz: true, vert: true))
		{
			return false;
		}
		float s = GlobalMembers.S(1f);
		sCur = default(TouchEvent);
		sCur.Game = true;
		sCur.When = BoardTick;
		sCur.X = (float)(b.GetColScreenX(c[0]) + 50) * s + (float)b.mX;
		sCur.Y = (float)(b.GetRowScreenY(c[1]) + 50) * s + (float)b.mY;
		sCur.X2 = (float)(b.GetColScreenX(c[2]) + 50) * s + (float)b.mX;
		sCur.Y2 = (float)(b.GetRowScreenY(c[3]) + 50) * s + (float)b.mY;
		sLog?.WriteLine("move " + BoardTick + " " + c[0] + "," + c[1] + ">" + c[2] + "," + c[3]);
		sAutoplayLeft--;
		sAutoplayMoves++;
		return true;
	}

	private static uint ParseSeed(string s)
	{
		if (string.IsNullOrEmpty(s) || !uint.TryParse(s, NumberStyles.Integer, CultureInfo.InvariantCulture, out uint v))
		{
			return 0;
		}
		return v;
	}

	private static List<TouchEvent> ParseEvents(string s)
	{
		List<TouchEvent> list = new List<TouchEvent>();
		if (string.IsNullOrEmpty(s))
		{
			return list;
		}
		foreach (string item in s.Split(';', StringSplitOptions.RemoveEmptyEntries))
		{
			int colon = item.IndexOf(':');
			if (colon < 0)
			{
				continue;
			}
			string when = item.Substring(0, colon).Trim();
			TouchEvent e = default(TouchEvent);
			e.Menu = when.StartsWith("m", StringComparison.Ordinal);
			e.When = int.Parse(e.Menu ? when.Substring(1) : when, CultureInfo.InvariantCulture);
			string[] ends = item.Substring(colon + 1).Split('>');
			ParsePoint(ends[0], out e.X, out e.Y);
			if (ends.Length > 1)
			{
				ParsePoint(ends[1], out e.X2, out e.Y2);
			}
			else
			{
				e.X2 = e.X;
				e.Y2 = e.Y;
			}
			list.Add(e);
		}
		return list;
	}

	private static void ParsePoint(string s, out float x, out float y)
	{
		string[] xy = s.Split(',');
		x = float.Parse(xy[0], CultureInfo.InvariantCulture);
		y = float.Parse(xy[1], CultureInfo.InvariantCulture);
	}

	private static StreamWriter OpenLog(string path)
	{
		if (string.IsNullOrEmpty(path))
		{
			return null;
		}
		StreamWriter w = new StreamWriter(path, append: false, new UTF8Encoding(false));
		w.AutoFlush = true;
		w.NewLine = "\n";
		return w;
	}
}
