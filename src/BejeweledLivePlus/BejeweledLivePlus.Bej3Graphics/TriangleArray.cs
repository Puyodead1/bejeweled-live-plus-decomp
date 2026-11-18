using SexyFramework.Graphics;

namespace BejeweledLivePlus.Bej3Graphics;

public class TriangleArray
{
	private SexyVertex2D[,] vertices_;

	private int capacity_;

	private int next_;

	public TriangleArray()
	{
		vertices_ = new SexyVertex2D[256, 3];
		capacity_ = 256;
		next_ = 0;
	}

	public void add(SexyVertex2D v1, SexyVertex2D v2, SexyVertex2D v3)
	{
		if (next_ >= capacity_)
		{
			expand();
		}
		vertices_[next_, 0] = v1;
		vertices_[next_, 1] = v2;
		vertices_[next_, 2] = v3;
		next_++;
	}

	public SexyVertex2D[,] toArray()
	{
		return vertices_;
	}

	public int count()
	{
		return next_;
	}

	public void clear()
	{
		next_ = 0;
	}

	private void expand()
	{
		SexyVertex2D[,] array = new SexyVertex2D[capacity_ + 256, 3];
		for (int i = 0; i < next_; i++)
		{
			ref SexyVertex2D reference = ref array[i, 0];
			reference = vertices_[i, 0];
			ref SexyVertex2D reference2 = ref array[i, 1];
			reference2 = vertices_[i, 1];
			ref SexyVertex2D reference3 = ref array[i, 2];
			reference3 = vertices_[i, 2];
		}
		vertices_ = array;
		capacity_ += 256;
	}
}
