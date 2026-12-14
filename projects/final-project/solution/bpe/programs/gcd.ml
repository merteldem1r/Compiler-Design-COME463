let rec gcd (a : int) (b : int) : int = if b = 0 then a else gcd b (a mod b)
let () = print_int (gcd 1071 462); print_newline ()
