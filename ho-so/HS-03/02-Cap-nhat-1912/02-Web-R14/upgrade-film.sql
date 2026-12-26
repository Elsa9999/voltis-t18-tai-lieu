-- Apply once to R10 only. Skip on new installations with dryer.sql.
ALTER TABLE dryer_config ADD COLUMN film_until INTEGER NOT NULL DEFAULT 0;
