; Generated from validated C Minor student IR
source_filename = "cminor"
target triple = "x86_64-pc-linux-gnu"

define internal i32 @square(i32 %arg0) {
entry:
  %v0 = alloca i32
  store i32 %arg0, ptr %v0
  %t0 = load i32, ptr %v0
  %t1 = load i32, ptr %v0
  %t2 = mul i32 %t0, %t1
  ret i32 %t2
}

define i32 @main() {
entry:
  %v0 = alloca i32
  %v1 = alloca i32
  %t0 = add i32 0, 0
  store i32 %t0, ptr %v0
  %t1 = add i32 0, 1
  store i32 %t1, ptr %v1
  br label %L0
L0:
  %t2 = load i32, ptr %v1
  %t3 = add i32 0, 5
  %cmp4 = icmp sle i32 %t2, %t3
  %t4 = zext i1 %cmp4 to i32
  %cond8 = icmp ne i32 %t4, 0
  br i1 %cond8, label %L1, label %L2
L1:
  %t5 = load i32, ptr %v0
  %t6 = load i32, ptr %v1
  %t7 = call i32 @square(i32 %t6)
  %t8 = add i32 %t5, %t7
  store i32 %t8, ptr %v0
  %t9 = load i32, ptr %v1
  %t10 = add i32 0, 1
  %t11 = add i32 %t9, %t10
  store i32 %t11, ptr %v1
  br label %L0
L2:
  %t12 = load i32, ptr %v0
  %t13 = add i32 0, 55
  %cmp14 = icmp ne i32 %t12, %t13
  %t14 = zext i1 %cmp14 to i32
  %cond24 = icmp ne i32 %t14, 0
  br i1 %cond24, label %L3, label %L4
L3:
  %t15 = add i32 0, 1
  ret i32 %t15
L4:
  %t16 = add i32 0, 0
  ret i32 %t16
}

