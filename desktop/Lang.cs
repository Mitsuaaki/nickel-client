using System.Globalization;
using System.Reflection;
using System.Text;
using System.Windows;
using System.Windows.Controls;
namespace Nickel.Desktop;

/// <summary>
/// Language of the launcher and of the in-game menu. English is the source: texts are written in English in the code
/// and looked up in the table of the chosen language when they are shown (<see cref="T"/>); a text without a
/// translation stays in English. The tables are the files the overlay uses too (i18n/out/&lt;code&gt;.bin, records
/// "english\x1Ftranslation\x1E"), embedded as Nickel.Lang.&lt;code&gt;.
/// The choice is [menu] language in the shared preferences, so the menu opens in the language picked here. The first
/// time, the language of Windows is taken when Nickel has it.
/// </summary>
internal static class Lang
{
 public static readonly (string Code, string Name)[] All =
 {
  ("en", "English"), ("es", "Español"), ("fr", "Français"), ("zh", "中文"), ("ja", "日本語"), ("pt", "Português"),
  ("it", "Italiano"), ("de", "Deutsch"), ("pl", "Polski"), ("ru", "Русский"), ("tr", "Türkçe"), ("ar", "العربية"),
 };
 private static Dictionary<string, string> table = new();
 public static int Index { get; private set; }
 public static string Code => All[Index].Code;
 public static bool RightToLeft => Code == "ar";

 private static int Find(string code) => Math.Max(0, Array.FindIndex(All, l => l.Code == code));

 /// <summary>Reads the saved language; without one, takes the language of Windows and saves it.</summary>
 public static void Load(bool save)
 {
  if (!save && Environment.GetEnvironmentVariable("NICKEL_REVIEW_LANG") is { Length: > 0 } forced) { Set(Find(forced), false); return; }   // review export in a given language
  var code = SharedPreferences.Read("menu", "language", "");
  if (code == "") { Set(Find(CultureInfo.CurrentUICulture.TwoLetterISOLanguageName), save); return; }
  Set(Find(code), false);
 }

 public static void Set(int index, bool save = true)
 {
  Index = Math.Clamp(index, 0, All.Length - 1);
  if (save) SharedPreferences.Write("menu", "language", Code);
  table = new();
  if (Index == 0) return;
  using var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("Nickel.Lang." + Code);
  if (stream == null) return;
  using var memory = new MemoryStream(); stream.CopyTo(memory);
  foreach (var record in Encoding.UTF8.GetString(memory.ToArray()).Split('\x1E'))
  {
   var cut = record.IndexOf('\x1F');
   if (cut > 0 && cut < record.Length - 1) table[record[..cut]] = record[(cut + 1)..];
  }
 }

 public static string T(string text) => text != null && table.TryGetValue(text, out var found) ? found : text ?? "";
 /// <summary>A translated sentence with values: F("Update to {0}", version).</summary>
 public static string F(string format, params object[] values) => string.Format(CultureInfo.InvariantCulture, T(format), values);
 /// <summary>An error as the player reads it: its sentence translated with its values (PlayerException), or its own text
 /// when Windows or .NET wrote it. Called when the text is shown: errors are made on worker threads.</summary>
 public static string Error(Exception error) => error is PlayerException told
  ? F(told.Sentence, told.Values.Select(value => value is Exception inner ? Error(inner) : value).ToArray()) : T(error.Message);
}

/// <summary>A text block that shows the translation of the text it is given.</summary>
internal sealed class Txt : TextBlock
{
 static Txt() => TextProperty.OverrideMetadata(typeof(Txt), new FrameworkPropertyMetadata(string.Empty, null, (_, value) => value is string text ? Lang.T(text) : ""));
 public Txt() { if (Lang.RightToLeft) FlowDirection = FlowDirection.RightToLeft; }
}
