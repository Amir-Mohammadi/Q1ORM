# VectorExample

This example writes three sample embeddings to PostgreSQL with a prepared Qt SQL
query, then ranks the documents by cosine distance (`<=>`) through Q1ORM. It
exits with a nonzero status if the results are missing or out of order. The
vectors are fixed, so no embedding service or API key is needed.

Build with Qt 6 and make sure the Qt PostgreSQL driver (`QPSQL`) is installed:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target VectorExample
```

If your local PostgreSQL instance has pgvector installed, run the example
from the repository root. It defaults to `sa@127.0.0.1:5432`, database `q1prm`,
with the same local demo password as `AppExample`.

```sh
./build/bin/VectorExample
```

Alternatively, start a dedicated PostgreSQL database with pgvector in Docker:

```sh
docker run --rm -d --name q1orm-vector-example \
  -e POSTGRES_DB=vector_example -e POSTGRES_PASSWORD=vector_example \
  -p 127.0.0.1:55432:5432 pgvector/pgvector:pg16-trixie
```

Once PostgreSQL is ready, run the example from the repository root:

```sh
Q1ORM_VECTOR_PORT=55432 Q1ORM_VECTOR_DATABASE=vector_example \
  Q1ORM_VECTOR_USER=postgres Q1ORM_VECTOR_PASSWORD=vector_example \
  ./build/bin/VectorExample
```

Expected result:

```text
Vector search passed: Exact match -> Similar document -> Unrelated document
```

For another server, set `Q1ORM_VECTOR_HOST`, `Q1ORM_VECTOR_PORT`,
`Q1ORM_VECTOR_DATABASE`, `Q1ORM_VECTOR_USER`, and `Q1ORM_VECTOR_PASSWORD` as needed.

Q1ORM creates `q1orm_vector_documents` and maps its normal fields. The example
enables pgvector and adds the `embedding vector(3)` column separately. The
database user needs permission to create the demo table and enable the
extension if it was not already enabled. The sample inserts are rolled back
after each run; the table and extension remain.

When finished with the Docker instance, run `docker stop q1orm-vector-example`.
