// Signed values, duplicates, array accesses and conditional branches.
volatile int input_values[8] = {7, -3, 12, 0, -3, 5, 1, -8};
volatile int sorted_values[8];
volatile int summary[4];

void insertion_sort() {
    for (int copy_index = 0; copy_index < 8; ++copy_index) {
        sorted_values[copy_index] = input_values[copy_index];
    }
    for (int i = 1; i < 8; ++i) {
        int value = sorted_values[i];
        int position = i;
        while (position > 0 && sorted_values[position - 1] > value) {
            sorted_values[position] = sorted_values[position - 1];
            --position;
        }
        sorted_values[position] = value;
    }
}

int find_value(int target) {
    int low = 0;
    int high = 7;
    while (low <= high) {
        int middle = (low + high) / 2;
        int value = sorted_values[middle];
        if (value == target) {
            return middle;
        }
        if (value < target) {
            low = middle + 1;
        } else {
            high = middle - 1;
        }
    }
    return -1;
}

int main() {
    insertion_sort();
    int sum = 0;
    for (int i = 0; i < 8; ++i) {
        sum += sorted_values[i];
    }
    summary[0] = sum;
    summary[1] = find_value(5);
    summary[2] = find_value(9);
    summary[3] = sorted_values[7] - sorted_values[0];
    return 0;
}
