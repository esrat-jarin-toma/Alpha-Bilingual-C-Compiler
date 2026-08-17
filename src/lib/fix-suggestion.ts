import type { Diagnostic } from "./compiler";

export type FixSuggestion = { en: string; bn: string };

const C_KEYWORDS = [
  "int",
  "float",
  "char",
  "void",
  "struct",
  "if",
  "else",
  "while",
  "for",
  "return",
  "break",
  "continue",
];

/** Damerau-Levenshtein distance — a single adjacent swap (e.g. retrun) costs 1. */
function editDistance(a: string, b: string): number {
  const rows = a.length + 1;
  const cols = b.length + 1;
  let prev = new Array<number>(cols);
  let cur = new Array<number>(cols);
  let prevPrev = new Array<number>(cols);
  for (let j = 0; j < cols; j++) prev[j] = j;
  for (let i = 1; i < rows; i++) {
    cur[0] = i;
    for (let j = 1; j < cols; j++) {
      const cost = a[i - 1] === b[j - 1] ? 0 : 1;
      const del = (prev[j] as number) + 1;
      const ins = (cur[j - 1] as number) + 1;
      const sub = (prev[j - 1] as number) + cost;
      cur[j] = Math.min(del, ins, sub);
      if (i > 1 && j > 1 && a[i - 1] === b[j - 2] && a[i - 2] === b[j - 1]) {
        cur[j] = Math.min(cur[j] as number, (prevPrev[j - 2] as number) + cost);
      }
    }
    [prevPrev, prev, cur] = [prev, cur, prevPrev];
  }
  return prev[cols - 1] as number;
}

const TOKEN_FIX: Record<string, FixSuggestion> = {
  ";": {
    en: "Put a semicolon ( ; ) at the end of this statement.",
    bn: "বিবৃতির শেষে সেমিকোলন ( ; ) দিন।",
  },
  ")": {
    en: "Put a closing bracket ( ) ) here to close the pair.",
    bn: "বন্ধনী বন্ধ করতে এখানে ) দিন।",
  },
  "(": {
    en: "Put an opening bracket ( ( ) here.",
    bn: "এখানে ( খোলা বন্ধনী দিন।",
  },
  "}": {
    en: "Put a closing brace ( } ) here to close the block.",
    bn: "ব্লক বন্ধ করতে এখানে } দিন।",
  },
  "{": {
    en: "Put an opening brace ( { ) here.",
    bn: "এখানে { দিন।",
  },
  "]": {
    en: "Put a closing square bracket ( ] ) here.",
    bn: "এখানে ] দিয়ে স্কয়ার ব্র্যাকেট বন্ধ করুন।",
  },
  ",": {
    en: "Put a comma ( , ) here to separate the items.",
    bn: "আইটেমগুলো আলাদা করতে এখানে , দিন।",
  },
  "=": {
    en: "Put an equals sign ( = ) here.",
    bn: "এখানে = চিহ্ন দিন।",
  },
  identifier: {
    en: "Write an identifier (a name) here — e.g. a variable or function name.",
    bn: "এখানে একটি নাম (identifier) লিখুন — যেমন ভেরিয়েবল বা ফাংশনের নাম।",
  },
  "integer literal": {
    en: "Write a number here.",
    bn: "এখানে একটি সংখ্যা লিখুন।",
  },
  "floating-point number": {
    en: "Write a decimal number here — e.g. 3.14.",
    bn: "এখানে দশমিক সংখ্যা লিখুন — যেমন 3.14।",
  },
  "string literal": {
    en: 'Write text inside double quotes here — e.g. "Hello".',
    bn: 'এখানে ডাবল কোটেশনের ভেতরে লেখা দিন — যেমন "Hello"।',
  },
  "end of file": {
    en: "The file ends too early — some opening { ( or [ was never closed. Add the missing closing symbol.",
    bn: "ফাইলটি অকালে শেষ — কোনো { ( [ বন্ধ করা হয়নি। বন্ধ করার চিহ্নটি যোগ করুন।",
  },
};

function tokenFix(tok: string): FixSuggestion {
  const t = tok.trim();
  if (TOKEN_FIX[t]) return TOKEN_FIX[t]!;
  const kw = /^keyword '([^']+)'$/.exec(t);
  if (kw) {
    return {
      en: `Use the keyword "${kw[1]}" here.`,
      bn: `এখানে "${kw[1]}" keyword-টি ব্যবহার করুন।`,
    };
  }
  if (/^[A-Za-z]+$/.test(t)) {
    return {
      en: `A "${t}" is expected here — write it where the arrow points.`,
      bn: `এখানে "${t}" প্রত্যাশিত — তীর যেখানে দেখাচ্ছে সেখানে সেটি লিখুন।`,
    };
  }
  return {
    en: `Add "${t}" here.`,
    bn: `এখানে "${t}" যোগ করুন।`,
  };
}

function keywordTypoFix(d: Diagnostic, lineText?: string): FixSuggestion | null {
  if (!lineText || !/Syntax error/.test(d.en)) return null;
  const start = Math.max(0, (d.col ?? 1) - 1);
  if (start >= lineText.length) return null;
  const m = /^[A-Za-z_][A-Za-z0-9_]*/.exec(lineText.slice(start));
  if (!m) return null;
  const word = m[0];
  if (C_KEYWORDS.includes(word)) return null;
  const low = word.toLowerCase();
  for (const kw of C_KEYWORDS) {
    if (low !== kw && editDistance(low, kw) <= 1) {
      return {
        en: `Did you mean the keyword "${kw}"? You wrote "${word}".`,
        bn: `আপনি কি "${kw}" keyword-টি লিখতে চেয়েছিলেন? আপনি লিখেছেন "${word}"।`,
      };
    }
  }
  return null;
}

export function fixSuggestion(d: Diagnostic, lineText?: string): FixSuggestion | null {
  const m = d.en;

  if (/Undeclared identifier/.test(m)) {
    const name = /'([^']+)'/.exec(m)?.[1] ?? "…";
    return {
      en: `Declare ${name} before using it. For a number: int ${name}; · a decimal: float ${name}; · a string: char ${name}[size];`,
      bn: `ব্যবহারের আগে ${name} ঘোষণা করুন। সংখ্যা হলে: int ${name}; · দশমিক হলে: float ${name}; · স্ট্রিং হলে: char ${name}[size];`,
    };
  }

  if (/Undeclared array/.test(m)) {
    const name = /'([^']+)'/.exec(m)?.[1] ?? "…";
    return {
      en: `Declare the array first, e.g. int ${name}[5]; then use ${name}[index].`,
      bn: `আগে অ্যারে ঘোষণা করুন, যেমন: int ${name}[5]; তারপর ${name}[index] ব্যবহার করুন।`,
    };
  }

  if (/Index .* out of bounds/.test(m)) {
    return {
      en: "Use a valid index between 0 and (size − 1).",
      bn: "সঠিক index ব্যবহার করুন — 0 থেকে (আকার − 1) এর মধ্যে।",
    };
  }

  if (/First argument of .* must be a string literal/.test(m)) {
    return {
      en: 'Put the format text inside double quotes: printf("Hello %d\\n", x);',
      bn: 'ফরম্যাট লেখাটি ডাবল কোটেশনের ভেতরে দিন: printf("Hello %d\\n", x);',
    };
  }

  if (/needs at least a format string/.test(m)) {
    return {
      en: 'Give a format string: printf("...", values);',
      bn: 'একটি ফরম্যাট স্ট্রিং দিন: printf("...", values);',
    };
  }

  if (/format expects \d+ argument/.test(m)) {
    return {
      en: "Match the number of values to the format specifiers (%d, %s, …).",
      bn: "ফরম্যাট specifier (%d, %s, …) এর সাথে value-র সংখ্যা মিলান।",
    };
  }

  if (/expects \d+ argument\(s\) but got \d+/.test(m)) {
    return {
      en: "Pass the exact number of arguments the function expects.",
      bn: "ফাংশন যতগুলো আর্গুমেন্ট আশা করে ঠিক ততগুলো দিন।",
    };
  }

  if (/Argument \d+ of .* must be a string/.test(m)) {
    return {
      en: "Pass a char array (string) for this argument.",
      bn: "এই আর্গুমেন্টের জন্য char array (স্ট্রিং) দিন।",
    };
  }

  if (/Argument \d+ of .* must be a number/.test(m)) {
    return {
      en: "Pass a number (int / float) for this argument.",
      bn: "এই আর্গুমেন্টের জন্য সংখ্যা (int / float) দিন।",
    };
  }

  if (/Call to undefined function/.test(m)) {
    const name = /'([^']+)'/.exec(m)?.[1];
    return {
      en: name
        ? `Define the function ${name} before main(), or use a built-in like printf / scanf.`
        : "Define the function before main(), or use a built-in like printf / scanf.",
      bn: name
        ? `main() এর আগে ${name} ফাংশনটি সংজ্ঞায়িত করুন, অথবা printf / scanf এর মতো built-in ব্যবহার করুন।`
        : "main() এর আগে ফাংশনটি সংজ্ঞায়িত করুন, অথবা printf / scanf এর মতো built-in ব্যবহার করুন।",
    };
  }

  if (/Function .* expects \d+ argument/.test(m)) {
    return {
      en: "Call the function with the number of parameters it was defined with.",
      bn: "ফাংশনটি যত প্যারামিটার দিয়ে সংজ্ঞায়িত, ঠিক তত আর্গুমেন্ট দিয়ে কল করুন।",
    };
  }

  if (/cannot be applied to a string/.test(m)) {
    return {
      en: "Strings cannot be used with arithmetic operators — use strcmp() / strcpy() instead.",
      bn: "স্ট্রিং-এ গাণিতিক অপারেটর চলে না — strcmp() / strcpy() ব্যবহার করুন।",
    };
  }

  if (/Cannot assign a string to/.test(m)) {
    return {
      en: "Use strcpy(dest, src); to copy a string into a char array.",
      bn: "স্ট্রিং কপি করতে strcpy(dest, src); ব্যবহার করুন।",
    };
  }

  if (/cannot be applied to a whole struct/.test(m)) {
    return {
      en: "Operate on the fields of the struct (s.member) instead of the whole struct.",
      bn: "পুরো struct-এ অপারেটর চালাবেন না — struct-এর field (s.member) এ চালান।",
    };
  }

  if (/requires a struct on the left/.test(m)) {
    return {
      en: "Use . on a struct value, or -> on a struct pointer.",
      bn: "struct value-তে . এবং struct pointer-এ -> ব্যবহার করুন।",
    };
  }

  if (/has no member named/.test(m)) {
    return {
      en: "Check the struct definition and use one of the declared member names.",
      bn: "struct-এর ঘোষণা দেখে সঠিক member নাম ব্যবহার করুন।",
    };
  }

  if (/Unknown struct type/.test(m)) {
    const sname = /struct\s+([^' ]+)/.exec(m)?.[1];
    return {
      en: sname
        ? `Define the struct before using it: struct ${sname} { int a; float b; };`
        : "Define the struct before using it.",
      bn: sname
        ? `ব্যবহারের আগে struct-টি ঘোষণা করুন: struct ${sname} { int a; float b; };`
        : "ব্যবহারের আগে struct-টি ঘোষণা করুন।",
    };
  }

  if (/Struct field .* cannot be a variable-length array/.test(m)) {
    return {
      en: "Give the struct field array a fixed size, e.g. char name[50];",
      bn: "struct-এর field অ্যারের আকার নির্দিষ্ট করুন, যেমন: char name[50];",
    };
  }

  if (/Duplicate member|Redeclaration of|Redefinition of/.test(m)) {
    const name = /'([^']+)'/.exec(m)?.[1];
    return {
      en: name
        ? `Remove the duplicate definition of "${name}" — a name can only be declared once in the same scope.`
        : "Remove the duplicate definition — a name can only be declared once in the same scope.",
      bn: name
        ? `"${name}" এর ডুপ্লিকেট ঘোষণা মুছুন — একই স্কোপে একটি নাম একবারই ঘোষণা করা যায়।`
        : "ডুপ্লিকেট ঘোষণা মুছুন — একই স্কোপে একটি নাম একবারই ঘোষণা করা যায়।",
    };
  }

  if (/Variable-length array has no size|Array size must be a positive integer/.test(m)) {
    return {
      en: "Give the array a positive integer size, e.g. int a[10];",
      bn: "অ্যারেটিকে ধনাত্মক integer আকার দিন, যেমন: int a[10];",
    };
  }

  if (/Illegal character/.test(m)) {
    const ch = /character '([^']+)'/.exec(m)?.[1];
    return {
      en: `Remove the invalid character${ch ? ` "${ch}"` : ""} — it is not valid C. Check for smart quotes “ ” or a stray symbol.`,
      bn: `অবৈধ অক্ষর${ch ? ` "${ch}"` : ""}টি মুছুন — এটা বৈধ C নয়। স্মার্ট কোটেশন “ ” বা অপ্রয়োজনীয় চিহ্ন আছে কিনা দেখুন।`,
    };
  }

  if (/Syntax error/.test(m)) {
    const typo = keywordTypoFix(d, lineText);
    if (typo) return typo;

    const missing = /(?:^|—)\s*missing (.+)$/.exec(m)?.[1];
    const unexpected = /unexpected (.+?)(?: —|$)/.exec(m)?.[1]?.trim();

    if (missing) {
      const miss = missing.trim();
      if (miss === "an expression") {
        return {
          en: "Write a value here (a number, variable or expression), or remove the operator that expects one.",
          bn: "এখানে একটি মান (সংখ্যা, ভেরিয়েবল বা এক্সপ্রেশন) লিখুন, অথবা যে অপারেটরটি মান আশা করছে সেটি মুছে দিন।",
        };
      }
      /* the message quotes tokens like ';' or ')' — strip the quotes so the
         token lookup below (keyed on ; ) } etc.) matches */
      return tokenFix(miss.replace(/^'|'$/g, ""));
    }

    if (unexpected) {
      if (unexpected === "'}'") {
        return {
          en: "There is an extra closing brace } — remove it, or check that every { has exactly one matching }.",
          bn: "একটি অতিরিক্ত ক্লোজিং ব্রেস } আছে — এটি মুছে দিন, বা প্রতিটি { এর ঠিক একটি } আছে কিনা দেখুন।",
        };
      }
      if (unexpected === "')'" || unexpected === "']'") {
        return {
          en: `There is an extra closing symbol ${unexpected} — remove it or match it with its opening symbol.`,
          bn: `একটি অতিরিক্ত ক্লোজিং চিহ্ন ${unexpected} আছে — এটি মুছে দিন বা এর খোলার চিহ্নের সাথে মেলান।`,
        };
      }
      if (/keyword '/.test(unexpected)) {
        return {
          en: `The ${unexpected} cannot be used here — check for a missing ; or ) at the end of the previous statement.`,
          bn: `এখানে ${unexpected} মানায় না — আগের বিবৃতির শেষে ; বা ) দেওয়া আছে কিনা দেখুন।`,
        };
      }
      return {
        en: `This line has an unexpected token (${unexpected}) — check the statement structure.`,
        bn: `এই লাইনে অপ্রত্যাশিত token (${unexpected}) আছে — বিবৃতির গঠন দেখুন।`,
      };
    }

    return {
      en: "Check this line for a missing ; { } ( ) or an incomplete statement. Compare with a working example.",
      bn: "এই লাইনে ; { } ( ) কোনটা মিসিং নাকি বিবৃতি অসম্পূর্ণ — দেখুন। একটি কাজ করা উদাহরণের সাথে মিলিয়ে দেখুন।",
    };
  }

  if (/Division by zero|Modulo by zero/.test(m)) {
    return {
      en: "Make sure the divisor is never zero before dividing.",
      bn: "ভাগ করার আগে নিশ্চিত হোন ভাজক (divisor) কখনো 0 নয়।",
    };
  }

  if (/not enough input provided/.test(m)) {
    return {
      en: 'Write the input in the "Program input" box below the source code.',
      bn: 'সোর্স কোডের নিচের "Program input" বক্সে ইনপুট লিখুন।',
    };
  }

  if (/No 'main' function/.test(m)) {
    return {
      en: "Add a main function: int main() { ... return 0; }",
      bn: "main ফাংশন যোগ করুন: int main() { ... return 0; }",
    };
  }

  if (/Stack overflow/.test(m)) {
    return {
      en: "The recursion is too deep — add a base case or rewrite it as a loop.",
      bn: "রিকার্শন খুব গভীর — base case যোগ করুন বা লুপ দিয়ে লিখুন।",
    };
  }

  if (/Execution limit/.test(m)) {
    return {
      en: "The program looks stuck in an infinite loop — check your loop conditions.",
      bn: "প্রোগ্রামটি ইনফাইনাইট লুপে আটকে গেছে মনে হচ্ছে — লুপের শর্ত দেখুন।",
    };
  }

  if (/invalid pointer|Taking the address of an invalid/.test(m)) {
    return {
      en: "Only take the address ( & ) of a declared variable, and only dereference a valid pointer.",
      bn: "শুধুমাত্র ঘোষিত ভেরিয়েবলের ঠিকানা ( & ) নিন, আর শুধুমাত্র বৈধ pointer-কে dereference করুন।",
    };
  }

  if (/Unknown struct member/.test(m)) {
    return {
      en: "Use a member that actually exists in the struct definition.",
      bn: "struct-এর ঘোষণায় সত্যিই যে member আছে সেটাই ব্যবহার করুন।",
    };
  }

  if (/Too many live pointers/.test(m)) {
    return {
      en: "Reduce the number of & addresses alive at the same time.",
      bn: "একসাথে যতগুলো & ঠিকানা বেঁচে থাকে তা কমিয়ে দিন।",
    };
  }

  if (/Implicit conversion/.test(m)) {
    return {
      en: "The values have different types — the compiler converted automatically; use matching types to silence this warning.",
      bn: "মানগুলোর ধরন ভিন্ন — কম্পাইলার নিজে রূপান্তর করেছে; ধরন মিলিয়ে দিলে এই সতর্কতা যাবে।",
    };
  }

  if (/Initialising/.test(m)) {
    return {
      en: "Initialise the variable with a value of the same type.",
      bn: "ভেরিয়েবলকে একই ধরনের মান দিয়ে initialize করুন।",
    };
  }

  if (/with a void value|assign a void value|Void value used in an expression|Cannot assign a void value/.test(m)) {
    return {
      en: "A void function returns nothing — do not use its result in an expression. Call it on its own: greet();",
      bn: "void ফাংশন কিছুই return করে না — তার ফলাফল expression-এ ব্যবহার করবেন না। আলাদা করে call করুন: greet();",
    };
  }

  if (/Cannot assign.*to a struct|Cannot assign struct|Cannot initialise.*struct|initialise int|Cannot assign int/.test(m)) {
    return {
      en: "Assign a value whose type matches the variable. struct = struct (same type), int = int, float = float.",
      bn: "ভেরিয়েবলের ধরনের সাথে মিলিয়ে মান দিন। struct-এ struct (একই ধরন), int-এ int, float-এ float।",
    };
  }

  if (/Condition cannot be a string/.test(m)) {
    return {
      en: "if / while needs a number, not text. For strings compare with strcmp(s1, s2) == 0.",
      bn: "if / while-এ সংখ্যা দরকার, লেখা নয়। স্ট্রিং তুলতে strcmp(s1, s2) == 0 ব্যবহার করুন।",
    };
  }

  if (/Condition cannot be a struct/.test(m)) {
    return {
      en: "if / while needs a number — compare the struct fields instead, e.g. s.marks > 40.",
      bn: "if / while-এ সংখ্যা দরকার — struct-এর field তুলুন, যেমন: s.marks > 40।",
    };
  }

  if (/Condition cannot be a void value/.test(m)) {
    return {
      en: "if / while needs a number — the function you called returns nothing, so use a real condition.",
      bn: "if / while-এ সংখ্যা দরকার — যে ফাংশনটি call করেছেন তা কিছু return করে না, তাই সঠিক শর্ত ব্যবহার করুন।",
    };
  }

  if (/requires integer operands/.test(m)) {
    return {
      en: "% works only with integers — use integers, or convert with (int) first.",
      bn: "% শুধু integer-এ চলে — integer ব্যবহার করুন, বা আগে (int) দিয়ে রূপান্তর করুন।",
    };
  }

  if (/missing a 'return' statement|Control may reach the end of a non-void function/.test(m)) {
    return {
      en: "Add a return statement with a value before the end of the function, e.g. return 0;",
      bn: "ফাংশনের শেষে মানসহ return দিন, যেমন: return 0;",
    };
  }

  if (/Returning a value from a void function/.test(m)) {
    return {
      en: "A void function cannot return a value — remove the value: just write return;",
      bn: "void ফাংশন মান return করতে পারে না — মানটি বাদ দিন: শুধু return; লিখুন।",
    };
  }

  if (/Missing return value/.test(m)) {
    return {
      en: "Write return <value>; — this function must return a value.",
      bn: "return <value>; লিখুন — এই ফাংশনকে মান return করতে হবে।",
    };
  }

  if (/Returning '.*' from a function declared/.test(m)) {
    return {
      en: "Return a value whose type matches the function's declared type.",
      bn: "ফাংশনের ঘোষিত ধরনের সাথে মিলিয়ে মান return করুন।",
    };
  }

  if (/Duplicate parameter name/.test(m)) {
    return {
      en: "Two parameters have the same name — rename one of them.",
      bn: "দুটি প্যারামিটারের নাম একই — যেকোনো একটি নতুন নাম দিন।",
    };
  }

  return null;
}

export const genericFix: FixSuggestion = {
  en: "Fix the problem reported on this line and recompile.",
  bn: "এই লাইনের সমস্যাটি ঠিক করে আবার কম্পাইল করুন।",
};
