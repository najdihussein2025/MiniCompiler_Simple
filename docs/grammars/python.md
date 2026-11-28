# The Python grammar

The grammar G = (VT, VN, P, S) that the parser uses, written as data in `src/core/parser/`.

* Start symbol: `Program`
* 86 productions, 35 non-terminals, 51 terminals

## Terminals

Names in capitals are token classes of the lexer; the others are written exactly as in the source.

```
NEWLINE  IDENTIFIER  pass  exit  (  )  import  .  =  +=  -=  *=  /=  //=  %=  print  ,  if  :  elif  else  while  for  in  range  INDENT  DEDENT  or  and  not  <  >  ==  !=  <=  >=  +  -  *  /  //  %  INT_LITERAL  FLOAT_LITERAL  STRING_LITERAL  True  False  input  int  float  str
```

## Non-terminals

```
Program  StmtList  Stmt  SimpleStmt  IdentTail  AssignOp  PrintStmt  PrintArgs  PrintRest  PrintArg  KeywordValue  ArgOpt  IfStmt  ElsePart  WhileStmt  ForStmt  RangeRest  RangeStep  Suite  Expr  OrTest  OrTail  AndTest  AndTail  NotTest  Comparison  CompTail  CompOp  ArithExpr  ArithTail  Term  TermTail  Factor  Atom  Conversion
```

## Productions

```
   1  Program → StmtList

   2  StmtList → Stmt StmtList
   3  StmtList → ε

   4  Stmt → SimpleStmt NEWLINE
   5  Stmt → IfStmt
   6  Stmt → WhileStmt
   7  Stmt → ForStmt

   8  SimpleStmt → IDENTIFIER IdentTail
   9  SimpleStmt → PrintStmt
  10  SimpleStmt → pass
  11  SimpleStmt → exit ( ArgOpt )
  12  SimpleStmt → import IDENTIFIER

  13  IdentTail → AssignOp Expr
  14  IdentTail → . exit ( ArgOpt )

  15  AssignOp → =
  16  AssignOp → +=
  17  AssignOp → -=
  18  AssignOp → *=
  19  AssignOp → /=
  20  AssignOp → //=
  21  AssignOp → %=

  22  PrintStmt → print ( PrintArgs )

  23  PrintArgs → PrintArg PrintRest
  24  PrintArgs → ε

  25  PrintRest → , PrintArg PrintRest
  26  PrintRest → ε

  27  PrintArg → Expr KeywordValue

  28  KeywordValue → = Expr
  29  KeywordValue → ε

  30  ArgOpt → Expr
  31  ArgOpt → ε

  32  IfStmt → if Expr : Suite ElsePart

  33  ElsePart → elif Expr : Suite ElsePart
  34  ElsePart → else : Suite
  35  ElsePart → ε

  36  WhileStmt → while Expr : Suite

  37  ForStmt → for IDENTIFIER in range ( Expr RangeRest ) : Suite

  38  RangeRest → , Expr RangeStep
  39  RangeRest → ε

  40  RangeStep → , Expr
  41  RangeStep → ε

  42  Suite → SimpleStmt NEWLINE
  43  Suite → NEWLINE INDENT Stmt StmtList DEDENT

  44  Expr → OrTest

  45  OrTest → AndTest OrTail

  46  OrTail → or AndTest OrTail
  47  OrTail → ε

  48  AndTest → NotTest AndTail

  49  AndTail → and NotTest AndTail
  50  AndTail → ε

  51  NotTest → not NotTest
  52  NotTest → Comparison

  53  Comparison → ArithExpr CompTail

  54  CompTail → CompOp ArithExpr CompTail
  55  CompTail → ε

  56  CompOp → <
  57  CompOp → >
  58  CompOp → ==
  59  CompOp → !=
  60  CompOp → <=
  61  CompOp → >=

  62  ArithExpr → Term ArithTail

  63  ArithTail → + Term ArithTail
  64  ArithTail → - Term ArithTail
  65  ArithTail → ε

  66  Term → Factor TermTail

  67  TermTail → * Factor TermTail
  68  TermTail → / Factor TermTail
  69  TermTail → // Factor TermTail
  70  TermTail → % Factor TermTail
  71  TermTail → ε

  72  Factor → - Factor
  73  Factor → + Factor
  74  Factor → Atom

  75  Atom → INT_LITERAL
  76  Atom → FLOAT_LITERAL
  77  Atom → STRING_LITERAL
  78  Atom → True
  79  Atom → False
  80  Atom → IDENTIFIER
  81  Atom → ( Expr )
  82  Atom → Conversion ( Expr )
  83  Atom → input ( ArgOpt )

  84  Conversion → int
  85  Conversion → float
  86  Conversion → str
```
