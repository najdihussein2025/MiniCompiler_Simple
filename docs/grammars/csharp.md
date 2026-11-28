# The C# grammar

The grammar G = (VT, VN, P, S) that the parser uses, written as data in `src/core/parser/`.

* Start symbol: `Program`
* 109 productions, 45 non-terminals, 56 terminals

## Terminals

Names in capitals are token classes of the lexer; the others are written exactly as in the source.

```
class  IDENTIFIER  {  }  using  ;  public  static  (  )  void  int  string  [  ]  double  float  char  bool  Console  .  Environment  return  =  +=  -=  *=  /=  %=  ++  --  if  else  while  for  ||  &&  ==  !=  <  >  <=  >=  +  -  *  /  %  !  INT_LITERAL  FLOAT_LITERAL  STRING_LITERAL  CHAR_LITERAL  true  false  Convert
```

## Non-terminals

```
Program  UsingList  ClassModifiers  MainMethod  MainAccess  MainType  MainParams  Stmt  Type  ConsoleStmt  ExitStmt  ArgOpt  ReturnStmt  ReturnValue  Block  StmtList  Declaration  InitOpt  AssignStmt  Assignment  AssignTail  IfStmt  ElsePart  WhileStmt  ForStmt  ForInit  Expr  OrExpr  OrTail  AndExpr  AndTail  EqExpr  EqTail  RelExpr  RelTail  AddExpr  AddTail  MulExpr  MulTail  Unary  Primary  MemberOpt  NumberType  ParenRest  CastType
```

## Productions

```
   1  Program → UsingList ClassModifiers class IDENTIFIER { MainMethod }

   2  UsingList → using IDENTIFIER ; UsingList
   3  UsingList → ε

   4  ClassModifiers → public ClassModifiers
   5  ClassModifiers → static ClassModifiers
   6  ClassModifiers → ε

   7  MainMethod → MainAccess static MainType IDENTIFIER ( MainParams ) Block

   8  MainAccess → public
   9  MainAccess → ε

  10  MainType → void
  11  MainType → int

  12  MainParams → string [ ] IDENTIFIER
  13  MainParams → ε

  14  Stmt → Declaration
  15  Stmt → AssignStmt
  16  Stmt → IfStmt
  17  Stmt → WhileStmt
  18  Stmt → ForStmt
  19  Stmt → ConsoleStmt
  20  Stmt → ExitStmt
  21  Stmt → ReturnStmt
  22  Stmt → Block

  23  Type → int
  24  Type → double
  25  Type → float
  26  Type → char
  27  Type → bool
  28  Type → string

  29  ConsoleStmt → Console . IDENTIFIER ( ArgOpt ) ;

  30  ExitStmt → Environment . IDENTIFIER ( Expr ) ;

  31  ArgOpt → Expr
  32  ArgOpt → ε

  33  ReturnStmt → return ReturnValue ;

  34  ReturnValue → Expr
  35  ReturnValue → ε

  36  Block → { StmtList }

  37  StmtList → Stmt StmtList
  38  StmtList → ε

  39  Declaration → Type IDENTIFIER InitOpt ;

  40  InitOpt → = Expr
  41  InitOpt → ε

  42  AssignStmt → Assignment ;

  43  Assignment → IDENTIFIER AssignTail

  44  AssignTail → = Expr
  45  AssignTail → += Expr
  46  AssignTail → -= Expr
  47  AssignTail → *= Expr
  48  AssignTail → /= Expr
  49  AssignTail → %= Expr
  50  AssignTail → ++
  51  AssignTail → --

  52  IfStmt → if ( Expr ) Stmt ElsePart

  53  ElsePart → else Stmt
  54  ElsePart → ε

  55  WhileStmt → while ( Expr ) Stmt

  56  ForStmt → for ( ForInit Expr ; Assignment ) Stmt

  57  ForInit → Declaration
  58  ForInit → AssignStmt

  59  Expr → OrExpr

  60  OrExpr → AndExpr OrTail

  61  OrTail → || AndExpr OrTail
  62  OrTail → ε

  63  AndExpr → EqExpr AndTail

  64  AndTail → && EqExpr AndTail
  65  AndTail → ε

  66  EqExpr → RelExpr EqTail

  67  EqTail → == RelExpr EqTail
  68  EqTail → != RelExpr EqTail
  69  EqTail → ε

  70  RelExpr → AddExpr RelTail

  71  RelTail → < AddExpr RelTail
  72  RelTail → > AddExpr RelTail
  73  RelTail → <= AddExpr RelTail
  74  RelTail → >= AddExpr RelTail
  75  RelTail → ε

  76  AddExpr → MulExpr AddTail

  77  AddTail → + MulExpr AddTail
  78  AddTail → - MulExpr AddTail
  79  AddTail → ε

  80  MulExpr → Unary MulTail

  81  MulTail → * Unary MulTail
  82  MulTail → / Unary MulTail
  83  MulTail → % Unary MulTail
  84  MulTail → ε

  85  Unary → ! Unary
  86  Unary → - Unary
  87  Unary → Primary

  88  Primary → INT_LITERAL
  89  Primary → FLOAT_LITERAL
  90  Primary → STRING_LITERAL
  91  Primary → CHAR_LITERAL
  92  Primary → true
  93  Primary → false
  94  Primary → IDENTIFIER MemberOpt
  95  Primary → NumberType . IDENTIFIER ( Expr )
  96  Primary → Convert . IDENTIFIER ( Expr )
  97  Primary → Console . IDENTIFIER ( )
  98  Primary → ( ParenRest

  99  MemberOpt → . IDENTIFIER ( ArgOpt )
 100  MemberOpt → ε

 101  NumberType → int
 102  NumberType → double
 103  NumberType → float

 104  ParenRest → CastType ) Unary
 105  ParenRest → Expr )

 106  CastType → int
 107  CastType → double
 108  CastType → float
 109  CastType → char
```
