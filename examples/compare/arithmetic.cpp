// Volatile operands keep the arithmetic in the generated machine code.
volatile int signed_a = -1234;
volatile int signed_b = 37;
volatile unsigned int unsigned_a = 53812u;
volatile unsigned int unsigned_b = 173u;
volatile int signed_results[4];
volatile unsigned int unsigned_results[6];
volatile long wide_results[4];

unsigned int gcd(unsigned int a, unsigned int b) {
    while (b != 0) {
        unsigned int remainder = a % b;
        a = b;
        b = remainder;
    }
    return a;
}

int main() {
    int a = signed_a;
    int b = signed_b;
    unsigned int x = unsigned_a;
    unsigned int y = unsigned_b;

    signed_results[0] = a / b;
    signed_results[1] = a % b;
    signed_results[2] = a + b;
    signed_results[3] = a - b;

    unsigned_results[0] = x / y;
    unsigned_results[1] = x % y;
    unsigned_results[2] = gcd(x, y);
    unsigned_results[3] = ((x & 0x0FF0u) ^ (y | 0xA000u));
    unsigned_results[4] = (x << 3) | (x >> 13);
    unsigned_results[5] = ~x;

    long product = (long)a * b;
    wide_results[0] = product;
    wide_results[1] = product / 100;
    wide_results[2] = product % 100;
    wide_results[3] = (long)x * y;
    return 0;
}
