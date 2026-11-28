# The C++ grammar

The grammar G = (VT, VN, P, S) that the parser uses, written as data in `src/core/parser/`.

* Start symbol: `Program`
* 89 productions, 38 non-terminals, 55 terminals

## Terminals

Names in capitals are token classes of the lexer; the others are written exactly as in the source.

```
int  main  (  )  DIRECTIVE  using  namespace  std  ;  {  }  IDENTIFIER  float  double  char  bool  string  =  +=  -=  *=  /=  %=  ++  --  if  else  while  for  cout  <<  endl  cin  >>  return  ||  &&  ==  !=  <  >  <=  >=  +  -  *  /  %  !  INT_LITERAL  FLOAT_LITERAL  STRING_LITERAL  CHAR_LITERAL  true  false
```

## Non-terminals

```
Program  Header  Block  StmtList  Stmt  Declaration  Type  InitOpt  AssignStmt  Assignment  AssignTail  IfStmt  ElsePart  WhileStmt  ForStmt  ForInit  OutputStmt  OutItem  OutValue  OutRest  InputStmt  InRest  ReturnStmt  Expr  OrExpr  OrTail  AndExpr  AndTail  EqExpr  EqTail  RelExpr  RelTail  AddExpr  AddTail  MulExpr  MulTail  Unary  Primary
```

## Productions

```
   1  Program → Header int main ( ) Block

   2  Header → DIRECTIVE Header
   3  Header → using namespace std ; Header
   4  Header → ε

   5  Block → { StmtList }

   6  StmtList → Stmt StmtList
   7  StmtList → ε

   8  Stmt → Declaration
   9  Stmt → AssignStmt
  10  Stmt → IfStmt
  11  Stmt → WhileStmt
  12  Stmt → ForStmt
  13  Stmt → OutputStmt
  14  Stmt → InputStmt
  15  Stmt → ReturnStmt
  16  Stmt → Block

  17  Declaration → Type IDENTIFIER InitOpt ;

  18  Type → int
  19  Type → float
  20  Type → double
  21  Type → char
  22  Type → bool
  23  Type → string

  24  InitOpt → = Expr
  25  InitOpt → ε

  26  AssignStmt → Assignment ;

  27  Assignment → IDENTIFIER AssignTail

  28  AssignTail → = Expr
  29  AssignTail → += Expr
  30  AssignTail → -= Expr
  31  AssignTail → *= Expr
  32  AssignTail → /= Expr
  33  AssignTail → %= Expr
  34  AssignTail → ++
  35  AssignTail → --

  36  IfStmt → if ( Expr ) Stmt ElsePart

  37  ElsePart → else Stmt
  38  ElsePart → ε

  39  WhileStmt → while ( Expr ) Stmt

  40  ForStmt → for ( ForInit Expr ; Assignment ) Stmt

  41  ForInit → Declaration
  42  ForInit → AssignStmt

  43  OutputStmt → cout OutItem OutRest ;

  44  OutItem → << OutValue

  45  OutValue → endl
  46  OutValue → AddExpr

  47  OutRest → OutItem OutRest
  48  OutRest → ε

  49  InputStmt → cin >> IDENTIFIER InRest ;

  50  InRest → >> IDENTIFIER InRest
  51  InRest → ε

  52  ReturnStmt → return Expr ;

  53  Expr → OrExpr

  54  OrExpr → AndExpr OrTail

  55  OrTail → || AndExpr OrTail
  56  OrTail → ε

  57  AndExpr → EqExpr AndTail

  58  AndTail → && EqExpr AndTail
  59  AndTail → ε

  60  EqExpr → RelExpr EqTail

  61  EqTail → == RelExpr EqTail
  62  EqTail → != RelExpr EqTail
  63  EqTail → ε

  64  RelExpr → AddExpr RelTail

  65  RelTail → < AddExpr RelTail
  66  RelTail → > AddExpr RelTail
  67  RelTail → <= AddExpr RelTail
  68  RelTail → >= AddExpr RelTail
  69  RelTail → ε

  70  AddExpr → MulExpr AddTail

  71  AddTail → + MulExpr AddTail
  72  AddTail → - MulExpr AddTail
  73  AddTail → ε

  74  MulExpr → Unary MulTail

  75  MulTail → * Unary MulTail
  76  MulTail → / Unary MulTail
  77  MulTail → % Unary MulTail
  78  MulTail → ε

  79  Unary → ! Unary
  80  Unary → - Unary
  81  Unary → Primary

  82  Primary → INT_LITERAL
  83  Primary → FLOAT_LITERAL
  84  Primary → STRING_LITERAL
  85  Primary → CHAR_LITERAL
  86  Primary → true
  87  Primary → false
  88  Primary → IDENTIFIER
  89  Primary → ( Expr )
```
