import { readFileSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const [command, checkout] = process.argv.slice(2);
if (!['build', 'check'].includes(command) || !checkout) {
  throw new Error('Usage: node generate.mjs <build|check> <built CyDoc directory>');
}
const root = resolve(checkout);
const pkg = JSON.parse(readFileSync(resolve(root, 'package.json'), 'utf8'));
if (pkg.name !== 'cydoc' || pkg.version !== '0.2.0') {
  throw new Error('CyNCC requires CyDoc 0.2.0.');
}
const config = fileURLToPath(new URL('./cydoc.config.json', import.meta.url));
const result = spawnSync(process.execPath, [resolve(root, pkg.bin.cydoc), command, config], {
  stdio: 'inherit'
});
if (result.error) throw result.error;
process.exitCode = result.status ?? 1;
