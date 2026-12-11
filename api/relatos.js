// Relatos de teste dos jogos (seção "Relatos de teste" da página). Qualquer pessoa envia, sem cadastro; o relato
// só aparece na página depois que o João aprova com o PIN da nuvem (api/_auth.js). Não guarda nome, e-mail,
// telefone nem o IP de quem enviou: só os campos abaixo e a data. Fica no mesmo Vercel Blob dos saves.
//
//   GET  (sem PIN)                    → { relatos: [...] }  os aprovados, do mais novo ao mais antigo
//   POST (sem PIN)  corpo JSON        → { ok: true }         entra como pendente
//        { console, jogo, plataforma, versao, resultado, conquistas, texto, site (armadilha: tem de vir vazio) }
//   GET  ?action=pendentes   (PIN)    → { relatos: [...] }   esperando aprovação
//   POST ?action=aprovar&id= (PIN)    → aprova (vai para a lista pública)
//   POST ?action=apagar&id=  (PIN)    → apaga (pendente ou aprovado)

import { storageReady, listAll, putBlob, readBlob, delBlobs } from './_store.js';
import { requirePin } from './_auth.js';

const PEND = 'relatos/pendentes/';
const APROV = 'relatos/aprovados/';
const MAX_PEND = 300;      // caixa cheia: recusa novos até o João olhar (sem guardar IP, é o freio contra enxurrada)
const MAX_PUBLICOS = 200;  // a página mostra os mais novos
const MAX_CORPO = 4096;

const CONSOLES = ['Game Boy', 'Game Boy Color', 'Game Boy Advance', 'NES', 'SNES', 'Nintendo 64', 'Nintendo DS',
  'Master System', 'Game Gear', 'SG-1000', 'Mega Drive', '32X', 'Sega CD', 'Saturn', 'Dreamcast', 'PC Engine',
  'PC Engine CD', 'PC-FX', 'PlayStation', 'Neo Geo', 'Neo Geo CD', 'Neo Geo Pocket', 'CPS1/CPS2', 'Atari 2600',
  'Atari 5200', 'Atari 7800', 'Atari Lynx', 'Atari Jaguar', '3DO', 'MSX', 'ColecoVision', 'Intellivision',
  'Vectrex', 'Virtual Boy', 'WonderSwan', 'Pokémon Mini', 'Game & Watch', 'Game.com', 'Mega Duck', 'Supervision',
  'Famicom Disk System', 'Super Game Boy', 'Outro'];
const PLATAFORMAS = ['Windows', 'Android', 'Linux', 'Navegador'];
const RESULTADOS = ['funciona', 'com problemas', 'não funciona'];
const CONQUISTAS = ['não testei', 'funcionaram', 'não funcionaram'];

const json = (data, status = 200) => new Response(JSON.stringify(data), {
  status, headers: { 'content-type': 'application/json; charset=utf-8', 'cache-control': 'no-store' },
});
const fail = (message, status = 400) => json({ error: message }, status);

// texto de uma linha (ou várias, no comentário), sem caracteres de controle
const limpa = (s, n, varias = false) => String(s ?? '')
  .replace(varias ? /[\u0000-\u0009\u000B-\u001F\u007F]/g : /[\u0000-\u001F\u007F]/g, ' ')
  .replace(/[ \t]+/g, ' ').replace(/\n{3,}/g, '\n\n').trim().slice(0, n);
// link, e-mail ou telefone no texto: recusa (spam e dado pessoal por engano)
const temContato = (s) => /https?:|www\.|\.(com|net|org|br|io|ru|xyz)\b|@[a-z0-9-]+\.|\b\d{2}[\s.-]?\d{4,5}[\s.-]?\d{4}\b/i.test(s);

// o Blob acrescenta um sufixo aleatório ao nome: o id são só os dois primeiros pedaços (data e 6 letras)
const idDe = (b, raiz) => (b.pathname.slice(raiz.length).match(/^[0-9]{13}-[a-z0-9]{6}/) || [''])[0];
const validoId = (id) => typeof id === 'string' && /^[0-9]{13}-[a-z0-9]{6}$/.test(id);

async function ler(raiz, max) {
  const blobs = (await listAll(raiz)).sort((a, b) => (b.pathname < a.pathname ? -1 : 1)).slice(0, max);
  const out = [];
  for (const b of blobs) {
    try {
      const r = JSON.parse(Buffer.from(await readBlob(b)).toString('utf8'));
      out.push({ ...r, id: idDe(b, raiz) });
    } catch { /* arquivo estragado: fica de fora */ }
  }
  return out;
}

export async function GET(request) {
  if (!storageReady()) return fail('Relatos indisponíveis agora.', 503);
  const action = new URL(request.url).searchParams.get('action');
  if (action === 'pendentes') {
    const denied = await requirePin(request); if (denied) return denied;
    return json({ relatos: await ler(PEND, MAX_PEND) });
  }
  if (action) return fail('Ação desconhecida.');
  return json({ relatos: await ler(APROV, MAX_PUBLICOS) });
}

export async function POST(request) {
  if (!storageReady()) return fail('Relatos indisponíveis agora.', 503);
  const url = new URL(request.url);
  const action = url.searchParams.get('action');
  if (action === 'aprovar' || action === 'apagar') {
    const denied = await requirePin(request); if (denied) return denied;
    const id = url.searchParams.get('id');
    if (!validoId(id)) return fail('Relato inválido.');
    const pend = (await listAll(PEND + id)).filter(b => idDe(b, PEND) === id);
    if (action === 'apagar') {
      const aprov = (await listAll(APROV + id)).filter(b => idDe(b, APROV) === id);
      if (!pend.length && !aprov.length) return fail('Esse relato não existe mais.', 404);
      await delBlobs([...pend, ...aprov]);
      return json({ ok: true });
    }
    if (!pend.length) return fail('Esse relato não está esperando aprovação.', 404);
    const corpo = await readBlob(pend[0]);
    await putBlob(`${APROV}${id}.json`, Buffer.from(corpo), { contentType: 'application/json' });
    await delBlobs(pend);
    return json({ ok: true });
  }
  if (action) return fail('Ação desconhecida.');

  const raw = await request.text();
  if (!raw || raw.length > MAX_CORPO) return fail('Relato grande demais.');
  let d;
  try { d = JSON.parse(raw); } catch { return fail('Relato inválido.'); }
  if (!d || typeof d !== 'object') return fail('Relato inválido.');
  if (d.site) return json({ ok: true });  // armadilha para robôs: finge que deu certo e não guarda
  const r = {
    at: Date.now(),
    console: limpa(d.console, 40),
    jogo: limpa(d.jogo, 80),
    plataforma: limpa(d.plataforma, 20),
    versao: limpa(d.versao, 12),
    resultado: limpa(d.resultado, 20),
    conquistas: limpa(d.conquistas, 20),
    texto: limpa(d.texto, 600, true),
  };
  if (!CONSOLES.includes(r.console)) return fail('Escolha o console.');
  if (r.jogo.length < 2) return fail('Escreva o nome do jogo.');
  if (!PLATAFORMAS.includes(r.plataforma)) return fail('Escolha onde você jogou.');
  if (!RESULTADOS.includes(r.resultado)) return fail('Diga se o jogo funcionou.');
  if (!CONQUISTAS.includes(r.conquistas)) r.conquistas = 'não testei';
  if (r.versao && !/^\d+(\.\d+){0,3}$/.test(r.versao)) r.versao = '';
  if (temContato(r.jogo + ' ' + r.texto)) return fail('Sem links, e-mails ou telefones no relato, por favor.');
  if ((await listAll(PEND)).length >= MAX_PEND) return fail('Muitos relatos esperando aprovação agora. Tente de novo em alguns dias.', 503);
  const id = `${r.at}-${Math.random().toString(36).slice(2, 8).padEnd(6, '0')}`;
  await putBlob(`${PEND}${id}.json`, JSON.stringify(r), { contentType: 'application/json' });
  return json({ ok: true });
}
