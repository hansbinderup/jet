using Jet;

// Validate never throws: it returns every problem, so an editor can mark them all.
var problems = JetProgram.Validate(File.ReadAllText("typo.jet.json"));

foreach (var p in problems)
    Console.WriteLine($"{p.Path}:{p.Line}:{p.Column} {p.Code}: {p.Message} ({p.Hint})");
// steps.fee:1:4 unknown_name: unknown name 'totl' (did you mean 'total'?)
// steps.total:1:29 unknown_field: Order has no field 'qnty' (did you mean 'qty'?)
