export type Sample = {
  id: string;
  en: string;
  bn: string;
  tag: "english" | "bangla" | "mixed" | "input" | "error";
  code: string;
  stdin: string;
};

export const SAMPLES: Sample[] = [
  {
    id: "hello-en",
    en: "1 · Hello world (English)",
    bn: "১ · হ্যালো ওয়ার্ল্ড (ইংরেজি)",
    tag: "english",
    stdin: "",
    code: `// Plain English C — nothing bilingual here.
int main() {
    printf("Hello from the bilingual C compiler!\\n");

    int a = 12;
    int b = 30;
    printf("%d + %d = %d\\n", a, b, a + b);
    return 0;
}
`,
  },
  {
    id: "hello-bn",
    en: "2 · Hello world (বাংলা only)",
    bn: "২ · হ্যালো ওয়ার্ল্ড (শুধু বাংলা)",
    tag: "bangla",
    stdin: "",
    code: `// সম্পূর্ণ বাংলা কীওয়ার্ড ও বাংলা নাম দিয়ে লেখা।
পূর্ণসংখ্যা main() {
    দেখাও("কম্পাইলার থেকে নমস্কার!\\n");

    পূর্ণসংখ্যা প্রথম = ১২;
    পূর্ণসংখ্যা দ্বিতীয় = ৩০;
    দেখাও("%d + %d = %d\\n", প্রথম, দ্বিতীয়, প্রথম + দ্বিতীয়);
    ফেরত ০;
}
`,
  },
  {
    id: "mixed",
    en: "3 · Mixed English + বাংলা",
    bn: "৩ · ইংরেজি ও বাংলা মিশ্রিত",
    tag: "mixed",
    stdin: "",
    code: `// English and বাংলা may be mixed freely in one file.
int main() {
    পূর্ণসংখ্যা ক = 7;
    int b = ৫;

    যদি (ক > b) {
        printf("ক (%d) is greater than b (%d)\\n", ক, b);
    } নাহলে {
        দেখাও("b বড়\\n");
    }

    জন্য (int i = 1; i <= 3; i++) দেখাও("step %d\\n", i);
    ফেরত 0;
}
`,
  },
  {
    id: "input-en",
    en: "4 · Read input, sum & average",
    bn: "৪ · ইনপুট নিয়ে যোগফল ও গড়",
    tag: "input",
    stdin: "4\n10 20 30 40\n",
    code: `// Reads n, then n numbers, and prints the sum and average.
int main() {
    int n;
    printf("How many numbers? ");
    scanf("%d", &n);

    int data[50];
    float total = 0.0;

    for (int i = 0; i < n; i++) {
        scanf("%d", &data[i]);
        total = total + data[i];
    }

    printf("Sum     = %.2f\\n", total);
    printf("Average = %.2f\\n", total / n);
    return 0;
}
`,
  },
  {
    id: "input-bn",
    en: "5 · Grade from marks (বাংলা input)",
    bn: "৫ · নম্বর থেকে গ্রেড (বাংলা ইনপুট)",
    tag: "input",
    stdin: "82\n",
    code: `পূর্ণসংখ্যা main() {
    পূর্ণসংখ্যা নম্বর;
    দেখাও("নম্বর দিন: ");
    নাও("%d", &নম্বর);

    যদি (নম্বর >= ৮০) {
        দেখাও("গ্রেড: A+\\n");
    } নাহলে যদি (নম্বর >= ৭০) {
        দেখাও("গ্রেড: A\\n");
    } নাহলে যদি (নম্বর >= ৬০) {
        দেখাও("গ্রেড: B\\n");
    } নাহলে {
        দেখাও("গ্রেড: F\\n");
    }
    ফেরত ০;
}
`,
  },
  {
    id: "loops",
    en: "6 · Loops, break & continue",
    bn: "৬ · লুপ, থামো ও চলো",
    tag: "mixed",
    stdin: "",
    code: `int main() {
    int i = 0;
    যতক্ষণ (i < 10) {
        i++;
        যদি (i % 2 == 0) চলো;      // continue
        যদি (i > 7) থামো;          // break
        printf("odd: %d\\n", i);
    }

    জন্য (int j = 5; j > 0; j--) {
        দেখাও("countdown %d\\n", j);
    }
    ফেরত 0;
}
`,
  },
  {
    id: "func-en",
    en: "7 · Functions & recursion (English)",
    bn: "৭ · ফাংশন ও রিকার্শন (ইংরেজি)",
    tag: "english",
    stdin: "7\n",
    code: `int factorial(int n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

int fib(int n) {
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}

int main() {
    int n;
    printf("n = ");
    scanf("%d", &n);
    printf("factorial(%d) = %d\\n", n, factorial(n));
    printf("fib(%d)       = %d\\n", n, fib(n));
    return 0;
}
`,
  },
  {
    id: "func-bn",
    en: "8 · Functions & recursion (বাংলা)",
    bn: "৮ · ফাংশন ও রিকার্শন (বাংলা)",
    tag: "bangla",
    stdin: "6\n",
    code: `পূর্ণসংখ্যা ফ্যাক্টরিয়াল(পূর্ণসংখ্যা সংখ্যা) {
    যদি (সংখ্যা <= ১) ফেরত ১;
    ফেরত সংখ্যা * ফ্যাক্টরিয়াল(সংখ্যা - ১);
}

পূর্ণসংখ্যা main() {
    পূর্ণসংখ্যা সংখ্যা;
    দেখাও("সংখ্যা = ");
    নাও("%d", &সংখ্যা);
    দেখাও("%d! = %d\\n", সংখ্যা, ফ্যাক্টরিয়াল(সংখ্যা));
    ফেরত ০;
}
`,
  },
  {
    id: "array",
    en: "9 · Array, max & reverse",
    bn: "৯ · অ্যারে, সর্বোচ্চ ও উল্টো",
    tag: "input",
    stdin: "5\n3 17 8 42 11\n",
    code: `int main() {
    int n;
    int a[100];
    scanf("%d", &n);
    for (int i = 0; i < n; i++) scanf("%d", &a[i]);

    int max = a[0];
    for (int i = 1; i < n; i++) {
        if (a[i] > max) max = a[i];
    }
    printf("max = %d\\n", max);

    দেখাও("উল্টো: ");
    জন্য (int i = n - 1; i >= 0; i--) দেখাও("%d ", a[i]);
    দেখাও("\\n");
    return 0;
}
`,
  },
  {
    id: "registers",
    en: "10 · Register pressure demo",
    bn: "১০ · রেজিস্টার চাপের উদাহরণ",
    tag: "english",
    stdin: "",
    code: `// Deeply nested expressions: watch phase 6 recycle registers.
int main() {
    int a = 3, b = 4, c = 5, d = 6;
    int r = ((a + b) * (c - d)) + ((a * c) - (b * d)) + (a + b + c + d);
    printf("r = %d\\n", r);
    return 0;
}
`,
  },
  {
    id: "optimize",
    en: "11 · Optimiser showcase",
    bn: "১১ · অপটিমাইজার প্রদর্শন",
    tag: "english",
    stdin: "",
    code: `// Every line below is simplified by phase 5.
int main() {
    int a = 2 * 3 + 4 * 5;   // constant folding
    int b = a * 1;           // algebraic identity
    int c = b + 0;           // algebraic identity
    int d = c * 0;           // strength reduction to 0
    printf("a=%d b=%d c=%d d=%d\\n", a, b, c, d);
    return 0;
}
`,
  },
  {
    id: "errors",
    en: "12 · Error demo",
    bn: "১২ · ত্রুটির উদাহরণ",
    tag: "error",
    stdin: "",
    code: `int main() {
    int a = 5;
    int a = 6;        // redeclaration
    b = a + 1;        // undeclared identifier
    float f = 2.5;
    int x = f % 2;    // '%' needs integers
    থামো;             // break outside a loop
    unknown(3);       // undefined function
    ফেরত 0;
}
`,
  },
  {
    id: "struct-result",
    en: "13 · Student result (struct + pointer)",
    bn: "১৩ · শিক্ষার্থীর ফলাফল (struct + pointer)",
    tag: "input",
    stdin: "101\nRahim Uddin\n80 75 90\n",
    code: `#include <stdio.h>

struct Student {
    int   id;
    char  name[50];
    float marks[3];
    float total;
    float average;
};

void calculateResult(struct Student *s) {
    s->total   = s->marks[0] + s->marks[1] + s->marks[2];
    s->average = s->total / 3;
}

void displayResult(struct Student s) {
    printf("\\n----- Student Result -----\\n");
    printf("ID      : %d\\n", s.id);
    printf("Name    : %s\\n", s.name);
    printf("Total   : %.2f\\n", s.total);
    printf("Average : %.2f\\n", s.average);
    if (s.average >= 80)      printf("Grade   : A+\\n");
    else if (s.average >= 70) printf("Grade   : A\\n");
    else if (s.average >= 60) printf("Grade   : B\\n");
    else if (s.average >= 50) printf("Grade   : C\\n");
    else if (s.average >= 40) printf("Grade   : D\\n");
    else                      printf("Grade   : F\\n");
}

int main() {
    struct Student student;
    printf("Enter Student ID: ");
    scanf("%d", &student.id);
    printf("Enter Student Name: ");
    scanf(" %[^\\n]", student.name);
    printf("Enter marks of 3 subjects:\\n");
    for (int i = 0; i < 3; i++) {
        printf("Subject %d: ", i + 1);
        scanf("%f", &student.marks[i]);
    }
    calculateResult(&student);
    displayResult(student);
    return 0;
}
`,
  },
  {
    id: "struct-bn",
    en: "14 · Book record (বাংলা struct)",
    bn: "১৪ · বইয়ের তথ্য (বাংলা struct)",
    tag: "mixed",
    stdin: "3 250.5\n",
    code: `কাঠামো Boi {
    পূর্ণসংখ্যা সংখ্যা;
    দশমিক দাম;
};

পূর্ণসংখ্যা main() {
    কাঠামো Boi b;
    লেখো("কয়টি বই ও প্রতি বইয়ের দাম দিন: ");
    নাও("%d %f", &b.সংখ্যা, &b.দাম);
    দশমিক মোট = b.সংখ্যা * b.দাম;
    লেখো("\\nবই     : %d\\n", b.সংখ্যা);
    লেখো("দাম    : %.2f\\n", b.দাম);
    লেখো("মোট    : %.2f\\n", মোট);
    ফেরত 0;
}
`,
  },
  {
    id: "largest-smallest",
    en: "15 · Largest / smallest (VLA + functions)",
    bn: "১৫ · সর্বোচ্চ / সর্বনিম্ন (VLA + ফাংশন)",
    tag: "input",
    stdin: "6\n12 7 25 8 14 3\n",
    code: `#include <stdio.h>

int findLargest(int arr[], int n) {
    int largest = arr[0];

    for (int i = 1; i < n; i++) {
        if (arr[i] > largest) {
            largest = arr[i];
        }
    }

    return largest;
}

int findSmallest(int arr[], int n) {
    int smallest = arr[0];

    for (int i = 1; i < n; i++) {
        if (arr[i] < smallest) {
            smallest = arr[i];
        }
    }

    return smallest;
}

int main() {
    int n;

    printf("Enter number of elements: ");
    scanf("%d", &n);

    int arr[n];

    printf("Enter %d elements:\\n", n);

    for (int i = 0; i < n; i++) {
        scanf("%d", &arr[i]);
    }

    int largest = findLargest(arr, n);
    int smallest = findSmallest(arr, n);

    printf("\\nLargest = %d\\n", largest);
    printf("Smallest = %d\\n", smallest);

    printf("Even numbers: ");
    for (int i = 0; i < n; i++) {
        if (arr[i] % 2 == 0) {
            printf("%d ", arr[i]);
        }
    }

    printf("\\nOdd numbers: ");
    for (int i = 0; i < n; i++) {
        if (arr[i] % 2 != 0) {
            printf("%d ", arr[i]);
        }
    }

    return 0;
}
`,
  },
  {
    id: "strings",
    en: "16 · Strings & names (arrays to functions)",
    bn: "১৬ · স্ট্রিং ও নাম (ফাংশনে অ্যারে)",
    tag: "input",
    stdin: "Rahim\n4\n10 20 30 40\n",
    code: `#include <stdio.h>

void greet(char name[], char msg[]) {
    printf("Hello %s! %s\\n", name, msg);
}

int sumArray(int a[], int n) {
    int total = 0;
    for (int i = 0; i < n; i++) {
        total = total + a[i];
    }
    return total;
}

int main() {
    char name[50];
    printf("Enter your name: ");
    scanf("%s", name);

    greet(name, "Welcome to the compiler!");

    int n;
    printf("Enter number of values: ");
    scanf("%d", &n);

    int values[n];
    printf("Enter %d values:\\n", n);
    for (int i = 0; i < n; i++) {
        scanf("%d", &values[i]);
    }

    printf("Sum = %d\\n", sumArray(values, n));

    char city[] = "Dhaka";
    char country[] = "Bangladesh";
    printf("I live in %s, %s\\n", city, country);
    return 0;
}
`,
  },
  {
    id: "string-functions",
    en: "17 · String library functions",
    bn: "১৭ · স্ট্রিং লাইব্রেরি ফাংশন",
    tag: "input",
    stdin: "hello world\nthird full line\nfourth full line\n",
    code: `#include <stdio.h>

int main() {
    char a[50], b[50];

    printf("Enter a full line: ");
    gets(a);
    printf("got: %s\\n", a);

    printf("Enter another (fgets): ");
    fgets(b, 50, stdin);
    printf("fgets: %s\\n", b);

    printf("Enter two strings: ");
    scanf("%s %s", a, b);

    printf("a=%s b=%s\\n", a, b);
    printf("len(a)=%d len(b)=%d\\n", strlen(a), strlen(b));

    if (strcmp(a, b) == 0) printf("both are equal\\n");
    else if (strcmp(a, b) < 0) printf("a comes before b\\n");
    else printf("a comes after b\\n");

    strcat(a, "!");
    printf("after strcat: a=%s\\n", a);

    char c[50];
    strcpy(c, b);
    printf("copied c=%s\\n", c);

    strrev(c);
    printf("reversed c=%s\\n", c);

    printf("first 'o' is at index %d\\n", strchr("hello", 'o'));
    printf("toupper('q')=%c\\n", toupper('q'));
    printf("atoi(\\"123\\")+1=%d\\n", atoi("123") + 1);

    int n = 9;
    printf("sqrt(9)=%.1f abs(-9)=%d pow(2,3)=%.0f\\n", sqrt(n), abs(-n), pow(2, 3));
    return 0;
}
`,
  },
  {
    id: "grade-book-200",
    en: "18 · Student Grade Book (200+ lines)",
    bn: "১৮ · শিক্ষার্থীর গ্রেড বুক (200+ লাইন)",
    tag: "input",
    stdin: "101\nRahim Uddin\n80 75 90\n6\n5 2 9 1 7 4\n9\n12\n6 9\n",
    code: `#include <stdio.h>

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
    printf("]\\n");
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
    printf("\\n----- Student Result -----\\n");
    printf("ID      : %d\\n", s.id);
    printf("Name    : %s\\n", s.name);
    printf("Marks   : %.2f  %.2f  %.2f\\n", s.marks[0], s.marks[1], s.marks[2]);
    printf("Total   : %.2f\\n", s.total);
    printf("Average : %.2f\\n", s.average);
    printf("Grade   : %c\\n", s.grade);
}

void greet(char name[], char msg[]) {
    printf("Hello %s! %s\\n", name, msg);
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
    scanf(" %[^\\n]", student.name);
    printf("Enter marks of 3 subjects:\\n");
    for (int i = 0; i < 3; i++) {
        printf("Subject %d: ", i + 1);
        scanf("%f", &student.marks[i]);
    }
    calculateResult(&student);
    displayStudent(student);

    // ---------- part 2: arrays + VLA + functions ----------
    int n;
    printf("\\nEnter number of array elements: ");
    scanf("%d", &n);
    int arr[n];
    printf("Enter %d numbers:\\n", n);
    for (int i = 0; i < n; i++) {
        scanf("%d", &arr[i]);
    }

    printf("Array      : ");
    printArray(arr, n);
    printf("Sum        : %d\\n", sumArray(arr, n));
    printf("Max        : %d\\n", findMax(arr, n));

    reverseArray(arr, n);
    printf("Reversed   : ");
    printArray(arr, n);

    printf("Palindrome : ");
    if (isPalindrome(arr, n)) printf("yes\\n");
    else printf("no\\n");

    bubbleSort(arr, n);
    printf("Sorted     : ");
    printArray(arr, n);

    int target;
    printf("\\nEnter a number to search: ");
    scanf("%d", &target);
    int pos = binarySearch(arr, n, target);
    if (pos >= 0) printf("%d found at index %d\\n", target, pos);
    else printf("%d not found\\n", target);

    printf("%d appears %d times\\n", target, countOccurrences(arr, n, target));

    // ---------- part 3: loops, break & continue ----------
    printf("\\nPrimes up to 30:\\n");
    for (int i = 2; i <= 30; i++) {
        if (i > 2 && i % 2 == 0) continue;
        if (isPrime(i)) printf("%d ", i);
    }
    printf("\\n");

    int sumEven = 0;
    int i = 1;
    while (1) {
        if (i > 100) break;
        if (i % 2 != 0) { i++; continue; }
        sumEven = sumEven + i;
        i++;
    }
    printf("Sum of even numbers 1..100 = %d\\n", sumEven);

    // ---------- part 4: recursion ----------
    int num;
    printf("\\nEnter a number for factorial/fibonacci: ");
    scanf("%d", &num);
    printf("%d!          = %d\\n", num, factorial(num));
    printf("fib(%d)      = %d\\n", num, fib(num));

    int a, b;
    printf("Enter two numbers for GCD/LCM: ");
    scanf("%d %d", &a, &b);
    printf("gcd(%d,%d) = %d\\n", a, b, gcd(a, b));
    printf("lcm(%d,%d) = %d\\n", a, b, lcm(a, b));

    // ---------- part 5: strings ----------
    greet(student.name, "Welcome to the compiler!");

    char city[] = "Dhaka";
    char country[] = "Bangladesh";
    printf("I live in %s, %s\\n", city, country);

    char firstName[] = "Rahim";
    char secondName[] = "Karim";
    printf("before: %s vs %s\\n", firstName, secondName);
    char temp[50];
    strcpy(temp, firstName);
    strcpy(firstName, secondName);
    strcpy(secondName, temp);
    printf("after : %s vs %s\\n", firstName, secondName);

    printf("len of \\"hello\\"  = %d\\n", strlen("hello"));
    printf("upper of 'q'     = %c\\n", toupper('q'));
    printf("sqrt(144)        = %.1f\\n", sqrt(144));
    printf("pow(2, 10)       = %.0f\\n", pow(2, 10));
    printf("abs(-15)         = %d\\n", abs(-15));

    return 0;
}
`,
  },
];
