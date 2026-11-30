-- Once, before schema.sql, on a database made for the first version of cloud save (accounts with linked devices:
-- only the test pair ever had rows). Its tables go; schema.sql makes the save codes' ones.
-- cd relay && wrangler d1 execute catch151-saves --remote --file migrate-accounts.sql -c wrangler-saves.toml [--env test]
DROP TABLE IF EXISTS accounts;
DROP TABLE IF EXISTS devices;
DROP TABLE IF EXISTS codes;
DROP TABLE IF EXISTS backups;
