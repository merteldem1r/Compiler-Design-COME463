let square (x : int) : int = x * x
let rec sum_range (f : int -> int) (a : int) (b : int) : int =
  if a > b then 0 else f a + sum_range f (a + 1) b
let () = print_int (sum_range square 1 5); print_newline ()
