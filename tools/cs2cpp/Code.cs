using System.Text;

namespace Cs2Cpp;

// Indented text output.
public sealed class Code
{
    readonly StringBuilder sb = new();
    public int Indent;

    public void Line(string s = "")
    {
        if (s.Length == 0)
        {
            sb.Append('\n');
            return;
        }
        sb.Append(' ', Indent * 4).Append(s).Append('\n');
    }

    public void Open(string head = null)
    {
        if (head != null) Line(head);
        Line("{");
        Indent++;
    }

    public void Close(string tail = "}")
    {
        Indent--;
        Line(tail);
    }

    public void Raw(string s) => sb.Append(s);
    public override string ToString() => sb.ToString();
    public int Length => sb.Length;
}
