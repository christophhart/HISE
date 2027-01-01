void advance(float& a, double& b)
{
	a += 0.5f;
	b += (double)a;
}

float test(float x)
{
	double sum = 0.0;
	for (int i = 0; i < 3; i++)
		advance(x, sum);
	return (float)sum + x;
}
