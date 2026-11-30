volatile int a, b, c;

void main(void)
{
    a = 1;
    b = 0;
    c = a / b;
    for (;;) { }
}