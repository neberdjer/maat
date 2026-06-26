ALTER TABLE feeds ADD COLUMN token TEXT NOT NULL DEFAULT gen_random_uuid()::text;
