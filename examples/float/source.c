volatile float a, b, c;

void main(void)
{
    a = 0.1f;
    b = 0.2f;
    c = a + b;
    for (;;) { }
}