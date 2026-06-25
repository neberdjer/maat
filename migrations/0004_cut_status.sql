ALTER TABLE episodes DROP CONSTRAINT episodes_status_check;
ALTER TABLE episodes ADD CONSTRAINT episodes_status_check CHECK (status IN
	('pending', 'downloading', 'transcribing', 'detecting', 'processing', 'cutting', 'done', 'error'));
