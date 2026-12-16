-- Schema for optional Postgres persistence (see README).
-- The app also runs this DDL itself on startup; this file is for
-- docker-compose init and for hosted Postgres (e.g. Supabase SQL editor).
-- Ids are assigned by the app (single instance), hence no SERIAL/IDENTITY.

CREATE TABLE IF NOT EXISTS notes (
    id    BIGINT PRIMARY KEY,
    title TEXT NOT NULL,
    body  TEXT NOT NULL DEFAULT ''
);
CREATE TABLE IF NOT EXISTS note_tags (
    note_id  BIGINT NOT NULL REFERENCES notes (id) ON DELETE CASCADE,
    position INTEGER NOT NULL,
    tag      TEXT NOT NULL,
    PRIMARY KEY (note_id, position)
);
