# The Java grammar

The grammar G = (VT, VN, P, S) that the parser uses, written as data in `src/core/parser/`.

* Start symbol: `Program`
* 104 productions, 43 non-terminals, 59 terminals

## Terminals

Names in capitals are token classes of the lexer; the others are written exactly as in the source.

```
public  class  IDENTIFIER  {  }  import  ;  .  Scanner  *  static  void  (  String  [  ]  )  int  double  float  char  boolean  =  new  System  return  +=  -=  *=  /=  %=  ++  --  if  else  while  for  ||  &&  ==  !=  <  >  <=  >=  +  -  /  %  !  INT_LITERAL  FLOAT_LITERAL  STRING_LITERAL  CHAR_LITERAL  true  false  Integer  Double  Float
```

## Non-terminals

```
Program  ImportList  NameRest  NamePart  MainMethod  Stmt  Type  ScannerDecl  SystemStmt  SystemTail  ArgOpt  ReturnStmt  Block  StmtList  Declaration  InitOpt  AssignStmt  Assignment  AssignTail  IfStmt  ElsePart  WhileStmt  ForStmt  ForInit  Expr  OrExpr  OrTail  AndExpr  AndTail  EqExpr  EqTail  RelExpr  RelTail  AddExpr  AddTail  MulExpr  MulTail  Unary  Primary  MemberOpt  LibraryClass  ParenRest  CastType
```

## Productions

```
   1  Program → ImportList public class IDENTIFIER { MainMethod }

   2  ImportList → import IDENTIFIER NameRest ; ImportList
   3  ImportList → ε

   4  NameRest → . NamePart NameRest
   5  NameRest → ε

   6  NamePart → IDENTIFIER
   7  NamePart → Scanner
   8  NamePart → *

   9  MainMethod → public static void IDENTIFIER ( String [ ] IDENTIFIER ) Block

  10  Stmt → Declaration
  11  Stmt → ScannerDecl
  12  Stmt → AssignStmt
  13  Stmt → IfStmt
  14  Stmt → WhileStmt
  15  Stmt → ForStmt
  16  Stmt → SystemStmt
  17  Stmt → ReturnStmt
  18  Stmt → Block

  19  Type → int
  20  Type → double
  21  Type → float
  22  Type → char
  23  Type → boolean
  24  Type → String

  25  ScannerDecl → Scanner IDENTIFIER = new Scanner ( System . IDENTIFIER ) ;

  26  SystemStmt → System . IDENTIFIER SystemTail ;

  27  SystemTail → . IDENTIFIER ( ArgOpt )
  28  SystemTail → ( Expr )

  29  ArgOpt → Expr
  30  ArgOpt → ε

  31  ReturnStmt → return ;

  32  Block → { StmtList }

  33  StmtList → Stmt StmtList
  34  StmtList → ε

  35  Declaration → Type IDENTIFIER InitOpt ;

  36  InitOpt → = Expr
  37  InitOpt → ε

  38  AssignStmt → Assignment ;

  39  Assignment → IDENTIFIER AssignTail

  40  AssignTail → = Expr
  41  AssignTail → += Expr
  42  AssignTail → -= Expr
  43  AssignTail → *= Expr
  44  AssignTail → /= Expr
  45  AssignTail → %= Expr
  46  AssignTail → ++
  47  AssignTail → --

  48  IfStmt → if ( Expr ) Stmt ElsePart

  49  ElsePart → else Stmt
  50  ElsePart → ε

  51  WhileStmt → while ( Expr ) Stmt

  52  ForStmt → for ( ForInit Expr ; Assignment ) Stmt

  53  ForInit → Declaration
  54  ForInit → AssignStmt

  55  Expr → OrExpr

  56  OrExpr → AndExpr OrTail

  57  OrTail → || AndExpr OrTail
  58  OrTail → ε

  59  AndExpr → EqExpr AndTail

  60  AndTail → && EqExpr AndTail
  61  AndTail → ε

  62  EqExpr → RelExpr EqTail

  63  EqTail → == RelExpr EqTail
  64  EqTail → != RelExpr EqTail
  65  EqTail → ε

  66  RelExpr → AddExpr RelTail

  67  RelTail → < AddExpr RelTail
  68  RelTail → > AddExpr RelTail
  69  RelTail → <= AddExpr RelTail
  70  RelTail → >= AddExpr RelTail
  71  RelTail → ε

  72  AddExpr → MulExpr AddTail

  73  AddTail → + MulExpr AddTail
  74  AddTail → - MulExpr AddTail
  75  AddTail → ε

  76  MulExpr → Unary MulTail

  77  MulTail → * Unary MulTail
  78  MulTail → / Unary MulTail
  79  MulTail → % Unary MulTail
  80  MulTail → ε

  81  Unary → ! Unary
  82  Unary → - Unary
  83  Unary → Primary

  84  Primary → INT_LITERAL
  85  Primary → FLOAT_LITERAL
  86  Primary → STRING_LITERAL
  87  Primary → CHAR_LITERAL
  88  Primary → true
  89  Primary → false
  90  Primary → IDENTIFIER MemberOpt
  91  Primary → LibraryClass . IDENTIFIER ( Expr )
  92  Primary → ( ParenRest

  93  MemberOpt → . IDENTIFIER ( ArgOpt )
  94  MemberOpt → ε

  95  LibraryClass → Integer
  96  LibraryClass → Double
  97  LibraryClass → Float
  98  LibraryClass → String

  99  ParenRest → CastType ) Unary
 100  ParenRest → Expr )

 101  CastType → int
 102  CastType → double
 103  CastType → float
 104  CastType → char
```
