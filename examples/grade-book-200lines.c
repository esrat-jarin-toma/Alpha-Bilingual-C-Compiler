#include <stdio.h>

// ============================================================
//  Student Grade Book  —  একটি 200 লাইনের C প্রোগ্রাম
//  যা এই কম্পাইলারের সব সাপোর্টেড ফিচার প্রদর্শন করে:
//    struct, pointer, function, recursion, array, VLA,
//    loop, break/continue, string, printf/scanf
// ============================================================

struct Student {
    int   id;
    char  name[50];
    float marks[3];
    float total;
    float average;
    char  grade;
};

int factorial(int n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

int fib(int n) {
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}

int isPrime(int n) {
    if (n < 2) return 0;
    for (int i = 2; i * i <= n; i++) {
        if (n % i == 0) return 0;
    }
    return 1;
}

int sumArray(int arr[], int n) {
    int total = 0;
    for (int i = 0; i < n; i++) {
        total = total + arr[i];
    }
    return total;
}

int findMax(int arr[], int n) {
    int max = arr[0];
    for (int i = 1; i < n; i++) {
        if (arr[i] > max) max = arr[i];
    }
    return max;
}

void reverseArray(int arr[], int n) {
    for (int i = 0; i < n / 2; i++) {
        int temp = arr[i];
        arr[i] = arr[n - 1 - i];
        arr[n - 1 - i] = temp;
    }
}

void printArray(int arr[], int n) {
    printf("[");
    for (int i = 0; i < n; i++) {
        printf("%d", arr[i]);
        if (i < n - 1) printf(", ");
    }
    printf("]\n");
}

void calculateResult(struct Student *s) {
    s->total = s->marks[0] + s->marks[1] + s->marks[2];
    s->average = s->total / 3;

    if (s->average >= 80)      s->grade = 'A';
    else if (s->average >= 70) s->grade = 'B';
    else if (s->average >= 60) s->grade = 'C';
    else if (s->average >= 40) s->grade = 'D';
    else                       s->grade = 'F';
}

void displayStudent(struct Student s) {
    printf("\n----- Student Result -----\n");
    printf("ID      : %d\n", s.id);
    printf("Name    : %s\n", s.name);
    printf("Marks   : %.2f  %.2f  %.2f\n", s.marks[0], s.marks[1], s.marks[2]);
    printf("Total   : %.2f\n", s.total);
    printf("Average : %.2f\n", s.average);
    printf("Grade   : %c\n", s.grade);
}

void greet(char name[], char msg[]) {
    printf("Hello %s! %s\n", name, msg);
}

int binarySearch(int arr[], int n, int target) {
    int low = 0;
    int high = n - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        if (arr[mid] == target) return mid;
        if (arr[mid] < target) low = mid + 1;
        else high = mid - 1;
    }
    return -1;
}

void bubbleSort(int arr[], int n) {
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - 1 - i; j++) {
            if (arr[j] > arr[j + 1]) {
                int t = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = t;
            }
        }
    }
}

int countOccurrences(int arr[], int n, int value) {
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (arr[i] == value) count++;
    }
    return count;
}

int isPalindrome(int arr[], int n) {
    for (int i = 0; i < n / 2; i++) {
        if (arr[i] != arr[n - 1 - i]) return 0;
    }
    return 1;
}

int gcd(int a, int b) {
    if (b == 0) return a;
    return gcd(b, a % b);
}

int lcm(int a, int b) {
    return (a * b) / gcd(a, b);
}

int main() {
    // ---------- part 1: struct + pointer ----------
    struct Student student;
    printf("Enter Student ID: ");
    scanf("%d", &student.id);
    printf("Enter Student Name: ");
    scanf(" %[^\n]", student.name);
    printf("Enter marks of 3 subjects:\n");
    for (int i = 0; i < 3; i++) {
        printf("Subject %d: ", i + 1);
        scanf("%f", &student.marks[i]);
    }
    calculateResult(&student);
    displayStudent(student);

    // ---------- part 2: arrays + VLA + functions ----------
    int n;
    printf("\nEnter number of array elements: ");
    scanf("%d", &n);
    int arr[n];
    printf("Enter %d numbers:\n", n);
    for (int i = 0; i < n; i++) {
        scanf("%d", &arr[i]);
    }

    printf("Array      : ");
    printArray(arr, n);
    printf("Sum        : %d\n", sumArray(arr, n));
    printf("Max        : %d\n", findMax(arr, n));

    reverseArray(arr, n);
    printf("Reversed   : ");
    printArray(arr, n);

    printf("Palindrome : ");
    if (isPalindrome(arr, n)) printf("yes\n");
    else printf("no\n");

    bubbleSort(arr, n);
    printf("Sorted     : ");
    printArray(arr, n);

    int target;
    printf("\nEnter a number to search: ");
    scanf("%d", &target);
    int pos = binarySearch(arr, n, target);
    if (pos >= 0) printf("%d found at index %d\n", target, pos);
    else printf("%d not found\n", target);

    printf("%d appears %d times\n", target, countOccurrences(arr, n, target));

    // ---------- part 3: loops, break & continue ----------
    printf("\nPrimes up to 30:\n");
    for (int i = 2; i <= 30; i++) {
        if (i > 2 && i % 2 == 0) continue;
        if (isPrime(i)) printf("%d ", i);
    }
    printf("\n");

    int sumEven = 0;
    int i = 1;
    while (1) {
        if (i > 100) break;
        if (i % 2 != 0) { i++; continue; }
        sumEven = sumEven + i;
        i++;
    }
    printf("Sum of even numbers 1..100 = %d\n", sumEven);

    // ---------- part 4: recursion ----------
    int num;
    printf("\nEnter a number for factorial/fibonacci: ");
    scanf("%d", &num);
    printf("%d!          = %d\n", num, factorial(num));
    printf("fib(%d)      = %d\n", num, fib(num));

    int a, b;
    printf("Enter two numbers for GCD/LCM: ");
    scanf("%d %d", &a, &b);
    printf("gcd(%d,%d) = %d\n", a, b, gcd(a, b));
    printf("lcm(%d,%d) = %d\n", a, b, lcm(a, b));

    // ---------- part 5: strings ----------
    greet(student.name, "Welcome to the compiler!");

    char city[] = "Dhaka";
    char country[] = "Bangladesh";
    printf("I live in %s, %s\n", city, country);

    char firstName[] = "Rahim";
    char secondName[] = "Karim";
    printf("before: %s vs %s\n", firstName, secondName);
    char temp[50];
    strcpy(temp, firstName);
    strcpy(firstName, secondName);
    strcpy(secondName, temp);
    printf("after : %s vs %s\n", firstName, secondName);

    printf("len of \"hello\"  = %d\n", strlen("hello"));
    printf("upper of 'q'     = %c\n", toupper('q'));
    printf("sqrt(144)        = %.1f\n", sqrt(144));
    printf("pow(2, 10)       = %.0f\n", pow(2, 10));
    printf("abs(-15)         = %d\n", abs(-15));

    return 0;
}