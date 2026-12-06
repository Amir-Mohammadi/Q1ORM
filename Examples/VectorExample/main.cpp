#include <Q1ORM.h>

#include <QCoreApplication>
#include <QDebug>
#include <QScopeGuard>
#include <QSqlQuery>
#include <QUuid>

struct Document
{
    int id = 0;
    QString title;
    QString sample_run;
};

struct DocumentMap
{
    static void ConfigureEntity(Q1Entity<Document>& entity)
    {
        entity.ToTableName("q1orm_vector_documents");
        entity.HasKey<&Document::id>().ValueGeneratedOnAdd();
        entity.Property<&Document::title>().IsRequired();
        entity.Property<&Document::sample_run>().IsRequired();
        // The pgvector column is managed by SQL below.
    }
};

class VectorContext : public Q1Context
{
public:
    explicit VectorContext(Q1Connection& connection)
    {
        SetConnection(&connection);
        RegisterEntity(&documents);
    }

    Q1Entity<Document> documents;

protected:
    void OnModelCreating(Q1ModelBuilder& builder) override
    {
        builder.ApplyMap<DocumentMap>();
    }
};

static int fail(const QString& step, const QString& error)
{
    qCritical().noquote() << step + ':' << error;
    return 1;
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    if (!QSqlDatabase::isDriverAvailable("QPSQL")) {
        return fail("QPSQL is not available", QStringLiteral("Qt %1 found SQL drivers [%2] in plugin paths [%3]. "
                                                             "Run with the Qt installation that provides QPSQL.")
                    .arg(QString::fromLatin1(qVersion()), QSqlDatabase::drivers().join(", "),
                         QCoreApplication::libraryPaths().join(", ")));
    }

    bool validPort = false;
    const int port = qEnvironmentVariable("Q1ORM_VECTOR_PORT", "5432").toInt(&validPort);
    if (!validPort || port < 1 || port > 65535)
        return fail("Invalid Q1ORM_VECTOR_PORT", "Use a port between 1 and 65535.");

    Q1Connection connection(Q1Driver::POSTGRE_SQL,
                             qEnvironmentVariable("Q1ORM_VECTOR_HOST", "127.0.0.1"),
                             qEnvironmentVariable("Q1ORM_VECTOR_DATABASE", "q1prm"),
                             qEnvironmentVariable("Q1ORM_VECTOR_USER", "sa"),
                             qEnvironmentVariable("Q1ORM_VECTOR_PASSWORD", "123"), port);
    VectorContext context(connection);
    if (!context.Initialize())
        return fail("Could not initialize the document table", context.GetLastError());
    if (!connection.Connect())
        return fail("Could not connect to PostgreSQL", connection.ErrorMessage());
    const auto disconnect = qScopeGuard([&connection] { connection.Disconnect(); });

    QSqlQuery schema(connection.database);
    if (!schema.exec("CREATE EXTENSION IF NOT EXISTS vector"))
        return fail("Could not enable pgvector", schema.lastError().text());
    if (!schema.exec("ALTER TABLE q1orm_vector_documents "
                     "ADD COLUMN IF NOT EXISTS embedding vector(3)"))
        return fail("Could not add the embedding column", schema.lastError().text());

    // Only rank rows from this run. Roll back the sample inserts on exit.
    auto transaction = connection.Transaction();
    if (!transaction.IsActive())
        return fail("Could not start the sample transaction", connection.ErrorMessage());
    const QString sampleRun = QUuid::createUuid().toString(QUuid::WithoutBraces);

    QSqlQuery insert(connection.database);
    if (!insert.prepare("INSERT INTO q1orm_vector_documents (title, sample_run, embedding) "
                        "VALUES (:title, :run, CAST(:embedding AS vector))"))
        return fail("Could not prepare the sample insert", insert.lastError().text());

    const struct { QString title; QString embedding; } samples[] = {
        {"Unrelated document", "[0,1,0]"},
        {"Exact match", "[1,0,0]"},
        {"Similar document", "[0.8,0.2,0]"},
    };
    for (const auto& sample : samples) {
        insert.bindValue(":title", sample.title);
        insert.bindValue(":run", sampleRun);
        insert.bindValue(":embedding", sample.embedding);
        if (!insert.exec())
            return fail("Could not insert the sample vector", insert.lastError().text());
    }

    const auto matches = context.documents.Select({"id", "title"})
        .WhereEqual("sample_run", sampleRun)
        .OrderBy("embedding <=> CAST(:embedding AS vector)")
        .Bind(":embedding", QStringLiteral("[1,0,0]"))
        .Limit(3)
        .ToList();
    if (!context.documents.GetLastError().isEmpty())
        return fail("Could not search for similar vectors", context.documents.GetLastError());

    QStringList actual;
    for (const auto& match : matches)
        actual.append(match.title);
    const QStringList expected{samples[1].title, samples[2].title, samples[0].title};
    if (actual != expected)
        return fail("Unexpected similarity ranking", "Got: " + actual.join(", ") +
                    "; expected: " + expected.join(", "));

    qInfo().noquote() << "Vector search passed:" << actual.join(" -> ");
    return 0;
}
