// Relatos de teste: formulário (sem cadastro), lista dos relatos aprovados e moderação com o PIN da nuvem.
// A rota é api/relatos.js. Tudo o que vem do servidor entra na página como texto (textContent), nunca como HTML.

const API = '/api/relatos';

const el = (tag, cls, txt) => {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (txt !== undefined) e.textContent = txt;
  return e;
};
const data = (ms) => {
  try { return new Date(ms).toLocaleDateString('pt-BR'); } catch { return ''; }
};

function cartao(r, moderar) {
  const li = el('li', 'rel-item');
  const tipo = r.resultado === 'funciona' ? 'ok' : r.resultado === 'não funciona' ? 'no' : 'meio';
  const topo = el('p', 'rel-top');
  topo.append(el('span', `rel-res rel-${tipo}`, r.resultado || ''), el('span', 'rel-meta',
    [r.console, r.plataforma, r.versao ? `Índigo ${r.versao}` : '', data(r.at)].filter(Boolean).join(' · ')));
  li.append(topo, el('h3', 'rel-jogo', r.jogo || ''));
  if (r.conquistas && r.conquistas !== 'não testei') li.append(el('p', 'rel-ra', `Conquistas: ${r.conquistas}`));
  if (r.texto) li.append(el('p', 'rel-txt', r.texto));
  if (moderar) li.append(moderar);
  return li;
}

async function carregar(lista, vazio) {
  try {
    const r = await fetch(API, { cache: 'no-store' });
    const j = await r.json();
    lista.replaceChildren(...(j.relatos || []).map((x) => cartao(x)));
    vazio.hidden = lista.children.length > 0;
    vazio.textContent = r.ok ? 'Ainda não há relatos aprovados. Seja a primeira pessoa a contar.' : (j.error || 'Não deu para carregar os relatos agora.');
  } catch {
    vazio.hidden = false;
    vazio.textContent = 'Não deu para carregar os relatos agora.';
  }
}

export function initRelatos() {
  const sec = document.getElementById('relatos');
  if (!sec) return;
  const form = sec.querySelector('#relForm');
  const msg = sec.querySelector('#relMsg');
  const lista = sec.querySelector('#relLista');
  const vazio = sec.querySelector('#relVazio');
  let carregou = false;
  // só busca a lista quando a seção chega perto da tela (a página não faz pedido à toa)
  const ver = () => { if (!carregou) { carregou = true; carregar(lista, vazio); } };
  if ('IntersectionObserver' in window) {
    const io = new IntersectionObserver((es) => { if (es.some((e) => e.isIntersecting)) { io.disconnect(); ver(); } }, { rootMargin: '400px' });
    io.observe(sec);
  } else ver();

  form.addEventListener('submit', async (ev) => {
    ev.preventDefault();
    const f = new FormData(form);
    const corpo = Object.fromEntries(['console', 'jogo', 'plataforma', 'versao', 'resultado', 'conquistas', 'texto', 'site'].map((k) => [k, String(f.get(k) || '')]));
    const btn = form.querySelector('button[type="submit"]');
    btn.disabled = true;
    msg.className = 'rel-msg';
    msg.textContent = 'Enviando...';
    try {
      const r = await fetch(API, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(corpo) });
      const j = await r.json().catch(() => ({}));
      if (r.ok) {
        form.reset();
        msg.classList.add('rel-msg-ok');
        msg.textContent = 'Obrigado! O relato aparece aqui depois de aprovado.';
      } else {
        msg.classList.add('rel-msg-erro');
        msg.textContent = j.error || 'Não deu para enviar agora. Tente de novo mais tarde.';
      }
    } catch {
      msg.classList.add('rel-msg-erro');
      msg.textContent = 'Sem conexão. Tente de novo mais tarde.';
    }
    btn.disabled = false;
    msg.focus();
  });

  initModeracao(sec, () => carregar(lista, vazio));
}

// moderação: só para quem tem o PIN da nuvem (o João). O PIN fica só na memória desta aba.
function initModeracao(sec, recarregar) {
  const abrir = sec.querySelector('#relModAbrir');
  const box = sec.querySelector('#relMod');
  if (!abrir || !box) return;
  const pinForm = box.querySelector('#relPinForm');
  const pend = box.querySelector('#relPend');
  const info = box.querySelector('#relModInfo');
  let pin = '';
  abrir.addEventListener('click', () => { box.hidden = !box.hidden; if (!box.hidden) pinForm.querySelector('input').focus(); });

  const listar = async () => {
    info.textContent = 'Carregando...';
    const r = await fetch(`${API}?action=pendentes`, { headers: { 'x-indigo-pin': pin }, cache: 'no-store' });
    const j = await r.json().catch(() => ({}));
    if (!r.ok) { info.textContent = j.error || 'Não deu para abrir.'; pin = ''; return; }
    pinForm.hidden = true;
    const itens = (j.relatos || []).map((x) => {
      const bar = el('p', 'rel-acoes');
      const ok = el('button', 'b-mini', 'Aprovar');
      const no = el('button', 'b-mini b-mini-no', 'Apagar');
      ok.type = no.type = 'button';
      const agir = async (acao) => {
        ok.disabled = no.disabled = true;
        const rr = await fetch(`${API}?action=${acao}&id=${encodeURIComponent(x.id)}`, { method: 'POST', headers: { 'x-indigo-pin': pin } });
        if (rr.ok) { bar.closest('li').remove(); info.textContent = `${pend.children.length} esperando aprovação.`; recarregar(); }
        else { const e = await rr.json().catch(() => ({})); info.textContent = e.error || 'Não deu certo.'; ok.disabled = no.disabled = false; }
      };
      ok.addEventListener('click', () => agir('aprovar'));
      no.addEventListener('click', () => agir('apagar'));
      bar.append(ok, no);
      return cartao(x, bar);
    });
    pend.replaceChildren(...itens);
    info.textContent = itens.length ? `${itens.length} esperando aprovação.` : 'Nenhum relato esperando aprovação.';
  };
  pinForm.addEventListener('submit', (ev) => {
    ev.preventDefault();
    pin = String(new FormData(pinForm).get('pin') || '');
    pinForm.reset();
    if (pin) listar().catch(() => { info.textContent = 'Sem conexão.'; });
  });
}
