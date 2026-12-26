CREATE TABLE IF NOT EXISTS accounts (
 user TEXT PRIMARY KEY, role TEXT NOT NULL CHECK(role IN ('admin','viewer','collector')),
 pass TEXT, enabled INTEGER NOT NULL DEFAULT 1 CHECK(enabled IN (0,1)), rev INTEGER NOT NULL DEFAULT 1,
 CHECK ((user='demoadmin' AND role='admin' AND enabled=1) OR (user<>'demoadmin' AND role<>'admin')),
 CHECK (pass IS NOT NULL OR user IN ('demoadmin','demoviewer'))
);
CREATE TABLE IF NOT EXISTS tickets (id TEXT PRIMARY KEY, user TEXT NOT NULL REFERENCES accounts(user), rev INTEGER NOT NULL, expires INTEGER NOT NULL);
CREATE INDEX IF NOT EXISTS expires_at ON tickets(expires);
INSERT OR IGNORE INTO accounts(user,role) VALUES ('demoadmin','admin'),('demoviewer','viewer');
