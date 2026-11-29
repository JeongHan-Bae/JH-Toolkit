# BDD Step Conventions

Describe behavior promised to callers as concrete inputs and observable results, including special and rejected inputs
when they are part of the API contract. Use Scenario Outlines or DataTables for related cases, and give each meaningful
operation in a roundtrip its own `When` step. `And` inherits the preceding `Given`, `When`, or `Then` kind.

Prefer a Scenario Outline with an Examples table when the same behavior needs several concrete input and expected
result combinations. Bind table columns through placeholders to small step methods; each row then runs as an independent
scenario with a clear expected outcome. Use a DataTable when several rows together form one structured input object.
Keep one Scenario Outline about one business operation; use separate scenarios when the operation or expected kind
of outcome changes. Do not use an operation column to dispatch unrelated workflows from one step method.

Small numbers and short categorical words may appear naturally in step sentences. Data that clearly assembles a
string belongs in a feature table: put raw records, payload text, repeated characters and counts, and other encoded
strings in DataTable or Examples cells rather than concatenating them into Given, When, or Then prose. Steps may encode
the declared table values into a simulated file, but must not invent the payload or boundary input inside C++ code.
An abstract description such as "long payload" or "complex input" is invalid even when the step implementation
happens to construct demanding data; the feature itself must state the concrete string-building values.
If one step sentence needs more than five parameters, put the values in a DataTable immediately below that step;
a long parameter list makes the business action difficult to read even when each value is individually simple.

Keep each Gherkin feature paired with its own `steps/<feature>_steps.hpp` file. Define that feature's step class and
single `StepDefinition` in the header, with step bodies inline. Use `.hpp` for step headers and one feature per header.
Place implementation details and load/stress testing in their appropriate suites. The runner loads each feature with
its matching definition.

For a business workflow, model a small domain (such as accounts, a matrix, or request routing) under
`jh_toolkit_bdd::simulated`. A nested namespace such as `jh_toolkit_bdd::simulated::controller` can group a domain.
Keep domain objects and their composition separate from Gherkin step state. Steps translate scenario inputs into
operations on the model and assert observable business results. Keep the simulation beside its feature's step class,
as in the controller routing scenario. Give rejected inputs and edge conditions their own scenarios; use deterministic
fixtures for collisions and concurrency.
