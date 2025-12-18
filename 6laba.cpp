#include <iostream>
#include <libpq-fe.h>

void checkResult(PGresult* res, PGconn* conn) {
    if (PQresultStatus(res) != PGRES_COMMAND_OK &&
        PQresultStatus(res) != PGRES_TUPLES_OK) {
        std::cerr << "Ошибка SQL: " << PQerrorMessage(conn) << std::endl;
        PQclear(res);
        PQfinish(conn);
        exit(1);
    }
}

int main() {
    setlocale(LC_ALL, "ru_RU.UTF-8");

    PGconn* conn = PQconnectdb(
        "dbname=postgres user=postgres password=postgresqlpass1 host=127.0.0.1 port=5432");

    if (PQstatus(conn) != CONNECTION_OK) {
        std::cerr << "Ошибка подключения к БД\n";
        return 1;
    }

    std::cout << "Подключение к БД успешно\n";

    PGresult* res = PQexec(conn, R"(

        CREATE TABLE IF NOT EXISTS authors (
            id SERIAL PRIMARY KEY,
            fullname TEXT UNIQUE NOT NULL
        );

        CREATE TABLE IF NOT EXISTS publishers (
            id SERIAL PRIMARY KEY,
            name TEXT UNIQUE NOT NULL
        );

        CREATE TABLE IF NOT EXISTS genres (
            id SERIAL PRIMARY KEY,
            name TEXT UNIQUE NOT NULL
        );

        CREATE TABLE IF NOT EXISTS readers (
            id SERIAL PRIMARY KEY,
            fullname TEXT UNIQUE NOT NULL
        );

        CREATE TABLE IF NOT EXISTS books (
            id SERIAL PRIMARY KEY,
            title TEXT NOT NULL,
            author_id INT REFERENCES authors(id),
            publisher_id INT REFERENCES publishers(id),
            genre_id INT REFERENCES genres(id),
            year INT,
            UNIQUE(title, author_id, publisher_id, genre_id, year)
        );

        CREATE TABLE IF NOT EXISTS loans (
            id SERIAL PRIMARY KEY,
            reader_id INT REFERENCES readers(id),
            book_id INT REFERENCES books(id),
            loan_date DATE,
            return_date DATE,
            UNIQUE(reader_id, book_id, loan_date)
        );
    )");
    checkResult(res, conn);
    PQclear(res);

    PQexec(conn, "INSERT INTO authors(fullname) VALUES ('Фёдор Достоевский'), ('Лев Толстой') ON CONFLICT DO NOTHING;");
    PQexec(conn, "INSERT INTO publishers(name) VALUES ('Эксмо'), ('АСТ') ON CONFLICT DO NOTHING;");
    PQexec(conn, "INSERT INTO genres(name) VALUES ('Роман'), ('Поэзия') ON CONFLICT DO NOTHING;");
    PQexec(conn, "INSERT INTO readers(fullname) VALUES ('Иван Иванов'), ('Пётр Петров') ON CONFLICT DO NOTHING;");

    PQexec(conn, R"(
        INSERT INTO books(title, author_id, publisher_id, genre_id, year)
        SELECT 'Преступление и наказание', a.id, p.id, g.id, 1866
        FROM authors a, publishers p, genres g
        WHERE a.fullname='Фёдор Достоевский'
          AND p.name='Эксмо'
          AND g.name='Роман'
        ON CONFLICT DO NOTHING;
    )");

    res = PQexec(conn, R"(
        SELECT b.title, a.fullname
        FROM books b
        JOIN authors a ON b.author_id = a.id;
    )");
    checkResult(res, conn);
    std::cout << "\n1) Каталог книг\n";
    PQclear(res);

    res = PQexec(conn, "SELECT title FROM books WHERE year < 1900;");
    checkResult(res, conn);
    std::cout << "2) Книги до 1900 года\n";
    PQclear(res);

    res = PQexec(conn, "SELECT COUNT(*) FROM books;");
    checkResult(res, conn);
    std::cout << "3) Количество книг\n";
    PQclear(res);

    res = PQexec(conn, R"(
        SELECT g.name, COUNT(b.id)
        FROM genres g
        LEFT JOIN books b ON g.id = b.genre_id
        GROUP BY g.name
        HAVING COUNT(b.id) > 0;
    )");
    checkResult(res, conn);
    std::cout << "4) Жанры с книгами\n";
    PQclear(res);

    res = PQexec(conn, R"(
        SELECT title FROM books
        WHERE author_id = (
            SELECT id FROM authors WHERE fullname='Фёдор Достоевский'
        );
    )");
    checkResult(res, conn);
    std::cout << "5) Книги Достоевского\n";
    PQclear(res);

    res = PQexec(conn, "SELECT * FROM readers WHERE fullname='x' OR '1'='1';");
    checkResult(res, conn);
    std::cout << "6) SQL-инъекция OR 1=1\n";
    PQclear(res);

    res = PQexec(conn, "SELECT title FROM books WHERE title='' UNION SELECT fullname FROM authors;");
    checkResult(res, conn);
    std::cout << "7) UNION-инъекция\n";
    PQclear(res);

    res = PQexec(conn, "UPDATE books SET year=2025 WHERE title='x' OR '1'='1';");
    checkResult(res, conn);
    std::cout << "8) Инъекция UPDATE\n";
    PQclear(res);

    res = PQexec(conn, "DELETE FROM loans WHERE id=1 OR '1'='1';");
    checkResult(res, conn);
    std::cout << "9) Инъекция DELETE\n";
    PQclear(res);

    res = PQexec(conn, R"(
        SELECT r.fullname, b.title
        FROM readers r
        LEFT JOIN loans l ON r.id = l.reader_id
        LEFT JOIN books b ON l.book_id = b.id
        WHERE l.return_date IS NULL;
    )");
    checkResult(res, conn);
    std::cout << "10) Читатели с невозвращёнными книгами\n";
    PQclear(res);

    PQfinish(conn);
    std::cout << "\nРабота программы завершена\n";
    return 0;
}
