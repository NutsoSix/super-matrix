// Opens file windows from the real editor's buttons and checks that they belong
// to the DAW window and never block the plugin. Needs Node 22+.
//   node ui_files_test.mjs <SuperMatrixUiHost.exe>
import { spawn } from 'node:child_process';
const [exe] = process.argv.slice(2);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const host = spawn(exe, ['45']);
let last = ''; const out = [];
host.stdout.on('data', d => { for (const l of String(d).split(/\r?\n/)) if (l) { last = l; out.push(l); } });
const exited = new Promise(r => host.on('exit', r));
let fails = 0;
const check = (ok, what) => { console.log((ok ? '  PASS  ' : '  FAIL  ') + what + (ok ? '' : '   <- ' + last)); if (!ok) fails++; };
const until = async (f, ms = 6000) => { for (let t = 0; t < ms; t += 100) { if (await f()) return true; await sleep(100); } return false; };

const count = () => (last.match(/\[dialog/g) || []).length;
const click = b => host.stdin.write(`click ${b}\n`);

await until(() => last.startsWith('modal=0'), 12000); await sleep(1000);
for (const b of ['LOAD SYX / MID', 'SAVE BANK']) {
  click(b);
  check(await until(() => /\[dialog [^\]]*owner=host\]/.test(last)), `${b}: the file window belongs to the DAW window`);
  check(/ front owner=host/.test(last), `${b}: in front`);
  const n = count(); click(b); await sleep(700);
  check(n === 1 && count() === 1, `${b}: a second click does not open a second window`);
  host.stdin.write('close\n');
  check(await until(() => last.startsWith('modal=0 hostEnabled=1') && count() === 0), `${b}: cancelled, nothing left open, DAW window usable`);
}
click(['LOAD SYX / MID', 'SAVE BANK'][0]); check(await until(() => count() === 1), 'opens again after a cancel');
host.stdin.write('quit\n');   // editor closed while a file window is open
await Promise.race([exited, sleep(8000)]);
check(out.at(-1) === 'closed cleanly', 'editor closes cleanly with a file window open');
console.log(fails ? `${fails} FAILED` : 'ALL PASSED'); host.kill(); process.exit(fails ? 1 : 0);
