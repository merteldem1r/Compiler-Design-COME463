let twice (f : int -> int) (x : int) : int = f (f x)
let pick (b : bool) : int -> int =
  if b then (fun (x : int) -> x + 1) else (fun (x : int) -> x * 10)

let () =
  print_int (twice (fun (n : int) -> n * n) 3); print_newline ();
  print_int (pick false 7); print_newline ()
