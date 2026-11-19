// cs2cpp: translates the decompiled C# of SexyFramework and BejeweledLivePlus into C++ against cpp/runtime.
//
// usage: dotnet run --project tools/cs2cpp -c Release -- <repoRoot> [sexy|game]...
//
// The output was frozen on 2026-11-19 and is hand-maintained since; this tool now refuses to run over it.
//
// Output:
//   cpp/generated/<module>/    one .h/.cpp per C# type, plus fwd.h, all.h, static_init.cpp, sources.cmake
//   cpp/generated/stubs/       declarations of every external (XNA, WP7Compat, BCL-not-in-runtime) member the
//                              translated code uses. The bodies throw NotImplementedException; phase 3 replaces them.
//   tools/cs2cpp/ownership.json  back-reference fields held as non-owning Ptr<T> (see Ownership.cs)
//   tools/cs2cpp/provided.json   external types implemented by hand in cpp/bcl and cpp/xna (see StubWriter.cs)
//   cpp/generated/report.txt   constructs that were emitted as cs::Unsupported(...)
//   cpp/generated/tables/      string tables from the .resx files (see Resx.cs)
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;

namespace Cs2Cpp;

public static class Program
{
    public static int Main(string[] args)
    {
        if (args.Length < 1)
        {
            Console.Error.WriteLine("usage: cs2cpp <repoRoot> [sexy|game]...");
            return 2;
        }
        string root = Path.GetFullPath(args[0]);
        bool reportHiding = args.Contains("--report-hiding");
        bool reportOrder = args.Contains("--report-order");
        bool reportOnly = reportHiding || reportOrder;
        // cpp/generated is hand-maintained since the output was frozen (cpp/generated/README.md); rerunning over it
        // would wipe out the hand edits.
        if (!reportOnly && File.Exists(Path.Combine(root, "cpp", "generated", "README.md")) && !args.Contains("--overwrite-frozen"))
        {
            Console.Error.WriteLine("cs2cpp: cpp/generated is frozen and edited by hand; see cpp/generated/README.md");
            return 2;
        }
        var wanted = args.Skip(1).Where(a => !a.StartsWith("--")).ToList();
        if (wanted.Count == 0) wanted.Add("sexy");

        var modules = new List<Module>
        {
            new("platform", Path.Combine(root, "src", "WP7Compat"), false),
            new("sexy", Path.Combine(root, "src", "SexyFramework"), wanted.Contains("sexy")),
        };
        if (wanted.Contains("game")) modules.Add(new("game", Path.Combine(root, "src", "BejeweledLivePlus"), true));
        // The game module builds on sexy, which must then be generated in the same run (the stubs are shared).
        if (wanted.Contains("game")) modules.First(m => m.Name == "sexy").Emit = true;

        var parse = new CSharpParseOptions(LanguageVersion.Latest);
        var trees = new List<SyntaxTree>();
        var treeModule = new Dictionary<SyntaxTree, Module>();
        foreach (var m in modules)
        {
            foreach (string f in Directory.EnumerateFiles(m.Dir, "*.cs", SearchOption.AllDirectories).OrderBy(f => f, StringComparer.Ordinal))
            {
                string rel = Path.GetRelativePath(m.Dir, f);
                if (rel.StartsWith("obj" + Path.DirectorySeparatorChar) || rel.StartsWith("bin" + Path.DirectorySeparatorChar)) continue;
                // Assembly attributes only: every project has one, and they collide in the single compilation.
                if (Path.GetFileName(f) == "AssemblyInfo.cs") continue;
                var tree = CSharpSyntaxTree.ParseText(File.ReadAllText(f), parse, f);
                trees.Add(tree);
                treeModule[tree] = m;
            }
        }

        var refs = References.Find();
        var comp = CSharpCompilation.Create("All", trees, refs,
            new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary, allowUnsafe: true,
                                         nullableContextOptions: NullableContextOptions.Disable));
        var errors = comp.GetDiagnostics().Where(d => d.Severity == DiagnosticSeverity.Error).ToList();
        if (errors.Count > 0)
        {
            foreach (var e in errors.Take(30)) Console.Error.WriteLine(e);
            Console.Error.WriteLine($"{errors.Count} compile errors; fix the references first.");
            return 1;
        }
        Console.WriteLine($"compiled {trees.Count} files");
        if (reportOnly)
        {
            if (reportHiding) HidingReport.Print(comp);
            if (reportOrder) OrderReport.Print(comp);
            return 0;
        }

        string outRoot = Path.Combine(root, "cpp", "generated");
        var ctx = new Context(comp, treeModule, root, outRoot);
        Mapping.Ctx = ctx;
        ctx.Collect();
        Ownership.Analyse(ctx, Path.Combine(root, "tools", "cs2cpp", "ownership.json"));

        foreach (var m in modules.Where(m => m.Emit))
        {
            var writer = new ModuleWriter(ctx, m);
            writer.Write();
            Console.WriteLine($"{m.Name}: {ctx.TypesOf(m).Count} types");
        }
        new StubWriter(ctx).Write(Path.Combine(outRoot, "stubs"));
        Resx.Write(root, modules.Where(m => m.Emit).Select(m => m.Dir), Path.Combine(outRoot, "tables"));
        ctx.WriteReport(Path.Combine(outRoot, "report.txt"));
        Console.WriteLine($"unsupported constructs: {ctx.UnsupportedCount} (see cpp/generated/report.txt)");
        return 0;
    }
}

public sealed class Module(string name, string dir, bool emit)
{
    public string Name { get; } = name;
    public string Dir { get; } = dir;
    public bool Emit { get; set; } = emit;
    public override string ToString() => Name;
}

static class References
{
    // .NET 8 reference assemblies (plus the Windows desktop pack, which WP7Compat may touch) and MonoGame.
    public static List<MetadataReference> Find()
    {
        var dirs = new List<string>();
        string dotnet = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "dotnet", "packs");
        foreach (string pack in new[] { "Microsoft.NETCore.App.Ref", "Microsoft.WindowsDesktop.App.Ref" })
        {
            string d = Path.Combine(dotnet, pack);
            if (!Directory.Exists(d)) continue;
            string ver = Directory.GetDirectories(d).Select(Path.GetFileName)
                .Where(v => v.StartsWith("8.0.")).OrderBy(v => Version.Parse(v)).LastOrDefault();
            if (ver != null) dirs.Add(Path.Combine(d, ver, "ref", "net8.0"));
        }
        string nuget = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".nuget", "packages",
                                    "monogame.framework.windowsdx", "3.8.4.1", "lib");
        if (Directory.Exists(nuget)) dirs.AddRange(Directory.GetDirectories(nuget));

        var refs = new List<MetadataReference>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (string dir in dirs)
            foreach (string dll in Directory.EnumerateFiles(dir, "*.dll"))
                if (seen.Add(Path.GetFileName(dll)))
                {
                    try { refs.Add(MetadataReference.CreateFromFile(dll)); } catch { }
                }
        return refs;
    }
}
