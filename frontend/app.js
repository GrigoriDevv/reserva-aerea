const API = {
  voos: "/api/voos",
  assentos: (idVoo) => `/api/voos/${idVoo}/assentos`,
  reservar: "/api/reservar",
  reset: "/api/reset",
};

const estado = {
  voos: [],
  vooSelecionado: null,
  assentos: [],
  setorSelecionado: 1,
  assentoSelecionado: null,
  reservaPendente: null,
};

const elementos = {
  listaVoos: document.getElementById("lista-voos"),
  totalVoos: document.getElementById("total-voos"),
  dashboard: document.getElementById("dashboard-assentos"),
  tituloMapa: document.getElementById("titulo-mapa"),
  mapa: document.getElementById("mapa-assentos"),
  statusVoo: document.getElementById("status-voo"),
  form: document.getElementById("form-reserva"),
  resultado: document.getElementById("resultado"),
  escolherAssento: document.getElementById("escolher-assento"),
  grupoAssento: document.getElementById("grupo-assento"),
  selectAssento: document.getElementById("assento"),
  btnReset: document.getElementById("btn-reset"),
  dialog: document.getElementById("dialog-alternativa"),
  dialogMensagem: document.getElementById("dialog-mensagem"),
  btnAceitar: document.getElementById("btn-aceitar"),
  btnRecusar: document.getElementById("btn-recusar"),
  legendaSetores: document.querySelectorAll(".legenda__item--setor"),
  labelsSetor: document.querySelectorAll("[data-setor-label]"),
};

function ehMobile() {
  return window.matchMedia("(max-width: 900px)").matches;
}

function primeiroAssentoLivreDoSetor(setor) {
  for (let numero = 1; numero <= 10; numero += 1) {
    const indice = numero - 1;
    if (setorDoAssento(numero) === setor && estado.assentos[indice] === 0) {
      return numero;
    }
  }
  return null;
}

function obterAssentoElemento(numero) {
  return elementos.mapa.querySelector(`[data-assento="${numero}"]`);
}

function atualizarLabelsSetor(setor) {
  elementos.labelsSetor.forEach((label) => {
    const ativo = Number(label.dataset.setorLabel) === setor;
    label.classList.toggle("radio-card--ativo", ativo);
  });

  elementos.legendaSetores.forEach((botao) => {
    const ativo = Number(botao.dataset.setor) === setor;
    botao.classList.toggle("legenda__item--ativo", ativo);
  });
}

function aplicarDestaqueMapa({ numero = null, setor = null, rolar = false } = {}) {
  const setorAtivo = setor ?? estado.setorSelecionado;

  elementos.mapa.querySelectorAll(".assento").forEach((el) => {
    const assentoNumero = Number(el.dataset.assento);
    const pertenceAoSetor = setorDoAssento(assentoNumero) === setorAtivo;
    const selecionado = numero !== null && assentoNumero === numero;

    el.classList.toggle("assento--setor-ativo", pertenceAoSetor);
    el.classList.toggle("assento--setor-inativo", !pertenceAoSetor);
    el.classList.toggle("assento--selecionado", selecionado);
    el.classList.toggle("assento--pulso", selecionado && rolar);
  });

  if (numero !== null) {
    estado.assentoSelecionado = numero;
    estado.setorSelecionado = setorDoAssento(numero);
  } else if (setor !== null) {
    estado.setorSelecionado = setor;
    estado.assentoSelecionado = null;
  }

  atualizarLabelsSetor(setorAtivo);

  if (!rolar) {
    return;
  }

  const alvo = numero ? obterAssentoElemento(numero) : obterAssentoElemento(primeiroAssentoLivreDoSetor(setorAtivo));

  if (ehMobile() && elementos.dashboard) {
    elementos.dashboard.scrollIntoView({ behavior: "smooth", block: "start" });
  }

  if (alvo) {
    window.setTimeout(() => {
      alvo.scrollIntoView({ behavior: "smooth", block: "center", inline: "center" });
      if (numero) {
        window.setTimeout(() => alvo.classList.remove("assento--pulso"), 1200);
      }
    }, ehMobile() ? 220 : 0);
  }
}

function focarSetor(setor, { rolar = true } = {}) {
  const radio = elementos.form.querySelector(`input[name="setor"][value="${setor}"]`);
  if (radio) {
    radio.checked = true;
  }

  estado.setorSelecionado = setor;
  estado.assentoSelecionado = null;
  atualizarSelectAssentos();
  aplicarDestaqueMapa({ setor, rolar });
}

function setorDoAssento(numero) {
  return numero <= 5 ? 1 : 2;
}

function mostrarResultado(mensagem, tipo = "info") {
  elementos.resultado.textContent = mensagem;
  elementos.resultado.className = `resultado resultado--show resultado--${tipo}`;
}

function limparResultado() {
  elementos.resultado.className = "resultado";
  elementos.resultado.textContent = "";
}

async function carregarVoos() {
  const resposta = await fetch(API.voos);
  if (!resposta.ok) {
    throw new Error("Não foi possível carregar os voos.");
  }

  const dados = await resposta.json();
  estado.voos = dados.voos;
  renderizarVoos(dados.voos);

  if (!estado.vooSelecionado && dados.voos.length > 0) {
    await selecionarVoo(dados.voos[0].id);
  } else if (estado.vooSelecionado) {
    await carregarAssentos(estado.vooSelecionado);
  }

  return dados;
}

function renderizarVoos(voos) {
  elementos.listaVoos.innerHTML = "";

  voos.forEach((voo) => {
    const cartao = document.createElement("button");
    const selecionado = estado.vooSelecionado === voo.id;

    cartao.type = "button";
    cartao.className = `voo-card${selecionado ? " voo-card--selecionado" : ""}${voo.lotado ? " voo-card--lotado" : ""}`;
    cartao.innerHTML = `
      <div class="voo-card__topo">
        <span class="voo-card__id">Voo ${voo.id}</span>
        <span class="voo-card__vagas">${voo.vagas_livres}/${voo.capacidade} vagas</span>
      </div>
      <strong class="voo-card__destino">${voo.destino}</strong>
      <div class="voo-card__meta">
        <span>${voo.dia}</span>
        <span>${voo.horario}</span>
      </div>
    `;

    cartao.addEventListener("click", () => {
      selecionarVoo(voo.id).catch(tratarErro);
    });

    elementos.listaVoos.appendChild(cartao);
  });

  const disponiveis = voos.filter((voo) => !voo.lotado).length;
  elementos.totalVoos.textContent = `${disponiveis} de ${voos.length} com vagas`;
  elementos.totalVoos.className = disponiveis > 0 ? "badge badge--livre" : "badge badge--lotado";
}

async function selecionarVoo(idVoo) {
  estado.vooSelecionado = idVoo;
  estado.assentoSelecionado = null;
  estado.setorSelecionado = 1;
  limparResultado();
  renderizarVoos(estado.voos);
  await carregarAssentos(idVoo);
  focarSetor(1, { rolar: ehMobile() });
}

async function carregarAssentos(idVoo) {
  const resposta = await fetch(API.assentos(idVoo));
  if (!resposta.ok) {
    throw new Error("Não foi possível carregar os assentos.");
  }

  const dados = await resposta.json();
  estado.assentos = dados.assentos;
  elementos.tituloMapa.textContent = `Mapa de assentos — ${dados.destino}`;
  renderizarMapa(dados);
  atualizarSelectAssentos();
  return dados;
}

function renderizarMapa(dados) {
  const setores = [
    { id: 1, titulo: "Setor fumante", inicio: 1, fim: 5, classe: "fumante" },
    { id: 2, titulo: "Setor não fumante", inicio: 6, fim: 10, classe: "naofumante" },
  ];

  elementos.mapa.innerHTML = "";

  setores.forEach((setorInfo) => {
    const bloco = document.createElement("section");
    bloco.className = `mapa-setor mapa-setor--${setorInfo.classe}`;
    bloco.dataset.setor = String(setorInfo.id);

    const titulo = document.createElement("h3");
    titulo.className = "mapa-setor__titulo";
    titulo.textContent = setorInfo.titulo;
    bloco.appendChild(titulo);

    const grade = document.createElement("div");
    grade.className = "mapa-setor__grade";

    for (let numero = setorInfo.inicio; numero <= setorInfo.fim; numero += 1) {
      const indice = numero - 1;
      const ocupado = dados.assentos[indice];
      const livre = ocupado === 0;
      const botao = document.createElement("button");

      botao.type = "button";
      botao.dataset.assento = String(numero);
      botao.className = `assento assento--${setorInfo.classe}`;
      if (!livre) botao.classList.add("assento--ocupado");
      if (estado.assentoSelecionado === numero) botao.classList.add("assento--selecionado");
      if (setorDoAssento(numero) === estado.setorSelecionado) {
        botao.classList.add("assento--setor-ativo");
      } else {
        botao.classList.add("assento--setor-inativo");
      }

      botao.innerHTML = `
        <span class="assento__numero">${numero}</span>
        <span class="assento__status">${livre ? "Livre" : "Ocupado"}</span>
      `;

      botao.disabled = !livre;
      botao.addEventListener("click", () => selecionarAssentoNoMapa(numero, setorInfo.id));
      grade.appendChild(botao);
    }

    bloco.appendChild(grade);
    elementos.mapa.appendChild(bloco);
  });

  if (dados.aviao_lotado) {
    elementos.statusVoo.textContent = "Avião lotado";
    elementos.statusVoo.className = "badge badge--lotado";
  } else {
    elementos.statusVoo.textContent = "Assentos disponíveis";
    elementos.statusVoo.className = "badge badge--livre";
  }

  atualizarLabelsSetor(estado.setorSelecionado);
}

function selecionarAssentoNoMapa(numero, setor) {
  const radio = elementos.form.querySelector(`input[name="setor"][value="${setor}"]`);
  if (radio) radio.checked = true;

  elementos.escolherAssento.checked = true;
  elementos.grupoAssento.hidden = false;
  atualizarSelectAssentos();
  elementos.selectAssento.value = String(numero);
  aplicarDestaqueMapa({ numero, setor, rolar: ehMobile() });
}

function selecionarAssentoNoFormulario(numero) {
  if (!numero) {
    aplicarDestaqueMapa({ setor: estado.setorSelecionado, rolar: ehMobile() });
    return;
  }

  const setor = setorDoAssento(numero);
  const radio = elementos.form.querySelector(`input[name="setor"][value="${setor}"]`);
  if (radio) radio.checked = true;

  estado.setorSelecionado = setor;
  aplicarDestaqueMapa({ numero, setor, rolar: true });
}

function atualizarSelectAssentos() {
  const setor = Number(elementos.form.querySelector('input[name="setor"]:checked').value);
  const opcoes = [];

  for (let numero = 1; numero <= 10; numero += 1) {
    const indice = numero - 1;
    const pertenceAoSetor = setorDoAssento(numero) === setor;
    const livre = estado.assentos[indice] === 0;

    if (pertenceAoSetor && livre) {
      opcoes.push(`<option value="${numero}">Assento ${numero}</option>`);
    }
  }

  elementos.selectAssento.innerHTML = opcoes.join("") || '<option value="">Nenhum assento livre</option>';
}

async function reservar(payload) {
  const resposta = await fetch(API.reservar, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(payload),
  });

  const dados = await resposta.json();
  if (!resposta.ok && !dados.codigo) {
    throw new Error(dados.mensagem || "Falha na reserva.");
  }

  return dados;
}

async function processarReserva(payload) {
  limparResultado();
  const dados = await reservar(payload);

  if (dados.sucesso) {
    mostrarResultado(
      `Reserva confirmada no voo ${dados.voo}! Assento ${dados.assento} no setor ${dados.setor}.`,
      "success"
    );
    estado.assentoSelecionado = null;
    await carregarVoos();
    return;
  }

  if (dados.codigo === "SETOR_LOTADO" && dados.setor_alternativo_disponivel) {
    estado.reservaPendente = payload;
    elementos.dialogMensagem.textContent =
      `${dados.mensagem} Deseja reservar no setor ${dados.setor_alternativo}?`;
    elementos.dialog.showModal();
    return;
  }

  if (dados.codigo === "PROXIMO_VOO") {
    mostrarResultado(dados.mensagem, "info");
    return;
  }

  mostrarResultado(dados.mensagem || "Não foi possível concluir a reserva.", "error");
}

function montarPayload() {
  if (!estado.vooSelecionado) {
    throw new Error("Selecione um voo antes de reservar.");
  }

  const setor = Number(elementos.form.querySelector('input[name="setor"]:checked').value);
  const payload = { voo: estado.vooSelecionado, setor };

  if (elementos.escolherAssento.checked) {
    const assento = Number(elementos.selectAssento.value);
    if (!assento) {
      throw new Error("Selecione um assento disponível.");
    }
    payload.assento = assento;
  }

  return payload;
}

function tratarErro(erro) {
  mostrarResultado(erro.message || "Erro inesperado.", "error");
}

elementos.form.addEventListener("submit", async (evento) => {
  evento.preventDefault();

  try {
    const payload = montarPayload();
    await processarReserva(payload);
  } catch (erro) {
    tratarErro(erro);
  }
});

elementos.form.querySelectorAll('input[name="setor"]').forEach((input) => {
  input.addEventListener("change", () => {
    focarSetor(Number(input.value), { rolar: ehMobile() });
  });
});

elementos.legendaSetores.forEach((botao) => {
  botao.addEventListener("click", () => {
    focarSetor(Number(botao.dataset.setor), { rolar: true });
  });
});

elementos.escolherAssento.addEventListener("change", () => {
  elementos.grupoAssento.hidden = !elementos.escolherAssento.checked;
  if (!elementos.escolherAssento.checked) {
    estado.assentoSelecionado = null;
    aplicarDestaqueMapa({ setor: estado.setorSelecionado, rolar: ehMobile() });
  } else {
    atualizarSelectAssentos();
    const numero = Number(elementos.selectAssento.value);
    selecionarAssentoNoFormulario(numero || null);
  }
});

elementos.selectAssento.addEventListener("change", () => {
  const numero = Number(elementos.selectAssento.value);
  selecionarAssentoNoFormulario(numero || null);
});

elementos.btnAceitar.addEventListener("click", async () => {
  elementos.dialog.close();
  if (!estado.reservaPendente) return;

  try {
    await processarReserva({
      ...estado.reservaPendente,
      aceita_alternativa: true,
    });
  } catch (erro) {
    tratarErro(erro);
  } finally {
    estado.reservaPendente = null;
  }
});

elementos.btnRecusar.addEventListener("click", async () => {
  elementos.dialog.close();
  if (!estado.reservaPendente) return;

  try {
    await processarReserva({
      ...estado.reservaPendente,
      aceita_alternativa: false,
    });
  } catch (erro) {
    tratarErro(erro);
  } finally {
    estado.reservaPendente = null;
  }
});

elementos.btnReset.addEventListener("click", async () => {
  if (!estado.vooSelecionado) return;

  if (!window.confirm("Reiniciar todos os assentos deste voo?")) return;

  try {
    const resposta = await fetch(API.reset, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ voo: estado.vooSelecionado }),
    });
    const dados = await resposta.json();
    if (!resposta.ok || !dados.sucesso) {
      throw new Error(dados.mensagem || "Falha ao reiniciar.");
    }
    estado.assentoSelecionado = null;
    limparResultado();
    await carregarVoos();
    mostrarResultado("Voo reiniciado com sucesso.", "success");
  } catch (erro) {
    tratarErro(erro);
  }
});

carregarVoos().catch(tratarErro);
