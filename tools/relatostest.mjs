// Teste da api/relatos.js com um Blob falso na memória (nada sai para a internet).
// uso (da raiz do site): node tools/relatostest.mjs
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';

const site = process.argv[2] || '.';
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'relatos-'));
fs.writeFileSync(path.join(tmp, '_store.js'), `
const mem = new Map();
let n = 0;
globalThis.__mem = mem;
export const storageReady = () => true;
export async function listAll(prefix) { return [...mem.keys()].filter(k => k.startsWith(prefix)).map(k => ({ pathname: k, url: k })); }
export async function putBlob(p, body) {
  const dot = p.lastIndexOf('.');
  const name = p.slice(0, dot) + '-' + 'Ab' + (n++).toString().padStart(4, 'x') + p.slice(dot);
  mem.set(name, Buffer.from(typeof body === 'string' ? body : body));
}
export async function readBlob(b) { return mem.get(b.pathname); }
export async function delBlobs(bs) { for (const b of bs) mem.delete(b.pathname); }
`);
fs.copyFileSync(path.join(site, 'api/_auth.js'), path.join(tmp, '_auth.js'));
fs.copyFileSync(path.join(site, 'api/relatos.js'), path.join(tmp, 'relatos.js'));
process.env.INDIGO_PIN = 'pin-de-teste';
const api = await import('file://' + path.join(tmp, 'relatos.js').replace(/\\/g, '/'));

let falhas = 0, checks = 0;
const check = (c, m) => { checks++; if (!c) { falhas++; console.log('  FALHA:', m); } };
const req = (method, q = '', body, pin) => new Request('https://x/api/relatos' + q, {
  method, body: body === undefined ? undefined : (typeof body === 'string' ? body : JSON.stringify(body)),
  headers: pin ? { 'x-indigo-pin': pin } : {},
});
const call = async (method, q, body, pin) => {
  const r = await (method === 'GET' ? api.GET : api.POST)(req(method, q, body, pin));
  return { status: r.status, j: await r.json().catch(() => ({})) };
};
const bom = { console: 'Game Boy Advance', jogo: 'Pokémon Emerald', plataforma: 'Android', versao: '2.9.0', resultado: 'funciona', conquistas: 'funcionaram', texto: 'Joguei 2 horas.\nSem travar.' };

let r = await call('POST', '', bom);
check(r.status === 200 && r.j.ok, 'envio válido');
r = await call('GET', '');
check(r.status === 200 && r.j.relatos.length === 0, 'pendente não aparece na lista pública');
r = await call('GET', '?action=pendentes');
check(r.status === 401, 'pendentes sem PIN: 401');
r = await call('GET', '?action=pendentes', undefined, 'errado');
check(r.status === 401, 'pendentes com PIN errado: 401');
r = await call('GET', '?action=pendentes', undefined, 'pin-de-teste');
check(r.status === 200 && r.j.relatos.length === 1, 'pendentes com PIN');
const id = r.j.relatos[0]?.id;
check(/^[0-9]{13}-[a-z0-9]{6}$/.test(id || ''), 'id sem o sufixo do Blob: ' + id);
check(r.j.relatos[0]?.texto === 'Joguei 2 horas.\nSem travar.', 'texto com quebra de linha preservada');
check(!('ip' in r.j.relatos[0]) && Object.keys(r.j.relatos[0]).sort().join() === 'at,conquistas,console,id,jogo,plataforma,resultado,texto,versao', 'só os campos do formulário: ' + Object.keys(r.j.relatos[0]).join());
r = await call('POST', '?action=aprovar&id=' + id);
check(r.status === 401, 'aprovar sem PIN: 401');
r = await call('POST', '?action=aprovar&id=' + id, undefined, 'pin-de-teste');
check(r.status === 200, 'aprovar com PIN');
r = await call('GET', '');
check(r.j.relatos.length === 1 && r.j.relatos[0].jogo === 'Pokémon Emerald', 'aprovado aparece na lista pública');
r = await call('GET', '?action=pendentes', undefined, 'pin-de-teste');
check(r.j.relatos.length === 0, 'aprovado sai dos pendentes');
r = await call('POST', '?action=apagar&id=' + id, undefined, 'pin-de-teste');
check(r.status === 200, 'apagar aprovado');
r = await call('GET', '');
check(r.j.relatos.length === 0, 'apagado some da lista');
r = await call('POST', '?action=aprovar&id=../../cloud', undefined, 'pin-de-teste');
check(r.status === 400, 'id com caminho: recusado');

// recusas
for (const [nome, corpo, esperado] of [
  ['console fora da lista', { ...bom, console: '<script>' }, 400],
  ['sem jogo', { ...bom, jogo: '' }, 400],
  ['sem resultado', { ...bom, resultado: 'talvez' }, 400],
  ['link no texto', { ...bom, texto: 'veja em https://spam.example' }, 400],
  ['e-mail no texto', { ...bom, texto: 'fala comigo fulano@gmail.com' }, 400],
  ['telefone no texto', { ...bom, texto: 'zap 11 98765-4321' }, 400],
  ['JSON quebrado', '{', 400],
  ['grande demais', { ...bom, texto: 'a'.repeat(5000) }, 400],
]) {
  r = await call('POST', '', corpo);
  check(r.status === esperado, `${nome}: ${r.status} (${r.j.error || ''})`);
}
r = await call('POST', '', { ...bom, site: 'robo' });
check(r.status === 200 && globalThis.__mem.size === 0, 'armadilha: robô recebe ok e nada é guardado');
r = await call('POST', '', { ...bom, texto: 'x'.repeat(800), versao: 'abc' });
const pend = (await call('GET', '?action=pendentes', undefined, 'pin-de-teste')).j.relatos;
check(pend.length === 1 && pend[0].texto.length === 600 && pend[0].versao === '', 'texto cortado em 600 e versão inválida vazia');
process.env.INDIGO_PIN = '';
r = await call('GET', '?action=pendentes', undefined, 'pin-de-teste');
check(r.status === 503, 'sem PIN configurado: moderação fechada');

console.log(`RESULTADO relatos: ${checks} verificações, ${falhas} falhas`);
fs.rmSync(tmp, { recursive: true, force: true });
process.exit(falhas ? 1 : 0);
