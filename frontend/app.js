const API = {
  assentos: "/api/assentos",
  reservar: "/api/reservar",
  reset: "/api/reset",
};

const estado = {
  assentos: [],
  setorSelecionado: 1,
  assentoSelecionado: null,
  reservaPendente: null,
};

const elementos = {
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
};

function setorDoAssento(numero) {
  return numero <= 5 ? 1 : 2;
}

function nomeSetor(setor) {
  return setor === 1 ? "fumante" : "não fumante";
}

function mostrarResultado(mensagem, tipo = "info") {
  elementos.resultado.textContent = mensagem;
  elementos.resultado.className = `resultado resultado--show resultado--${tipo}`;
}

function limparResultado() {
  elementos.resultado.className = "resultado";
  elementos.resultado.textContent = "";
}

async function carregarAssentos() {
  const resposta = await fetch(API.assentos);
  if (!resposta.ok) {
    throw new Error("Não foi possível carregar os assentos.");
  }

  const dados = await resposta.json();
  estado.assentos = dados.assentos;
  renderizarMapa(dados);
  atualizarSelectAssentos();
  return dados;
}

function renderizarMapa(dados) {
  elementos.mapa.innerHTML = "";

  dados.assentos.forEach((ocupado, indice) => {
    const numero = indice + 1;
    const setor = setorDoAssento(numero);
    const botao = document.createElement("button");
    const livre = ocupado === 0;

    botao.type = "button";
    botao.className = `assento assento--${setor === 1 ? "fumante" : "naofumante"}`;
    if (!livre) botao.classList.add("assento--ocupado");
    if (estado.assentoSelecionado === numero) botao.classList.add("assento--selecionado");

    botao.innerHTML = `
      <span class="assento__numero">${numero}</span>
      <span class="assento__status">${livre ? "Livre" : "Ocupado"}</span>
    `;

    botao.disabled = !livre;
    botao.addEventListener("click", () => selecionarAssentoNoMapa(numero, setor));
    elementos.mapa.appendChild(botao);
  });

  if (dados.aviao_lotado) {
    elementos.statusVoo.textContent = "Avião lotado";
    elementos.statusVoo.className = "badge badge--lotado";
  } else {
    elementos.statusVoo.textContent = "Assentos disponíveis";
    elementos.statusVoo.className = "badge badge--livre";
  }
}

function selecionarAssentoNoMapa(numero, setor) {
  estado.assentoSelecionado = numero;
  estado.setorSelecionado = setor;

  const radio = elementos.form.querySelector(`input[name="setor"][value="${setor}"]`);
  if (radio) radio.checked = true;

  elementos.escolherAssento.checked = true;
  elementos.grupoAssento.hidden = false;
  elementos.selectAssento.value = String(numero);

  carregarAssentos().catch(tratarErro);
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
      `Reserva confirmada! Assento ${dados.assento} no setor ${dados.setor}.`,
      "success"
    );
    estado.assentoSelecionado = null;
    await carregarAssentos();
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
  const setor = Number(elementos.form.querySelector('input[name="setor"]:checked').value);
  const payload = { setor };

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
    estado.setorSelecionado = Number(input.value);
    estado.assentoSelecionado = null;
    atualizarSelectAssentos();
    carregarAssentos().catch(tratarErro);
  });
});

elementos.escolherAssento.addEventListener("change", () => {
  elementos.grupoAssento.hidden = !elementos.escolherAssento.checked;
  if (!elementos.escolherAssento.checked) {
    estado.assentoSelecionado = null;
    carregarAssentos().catch(tratarErro);
  } else {
    atualizarSelectAssentos();
  }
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
  if (!window.confirm("Reiniciar todos os assentos deste voo?")) return;

  try {
    const resposta = await fetch(API.reset, { method: "POST" });
    const dados = await resposta.json();
    if (!resposta.ok || !dados.sucesso) {
      throw new Error(dados.mensagem || "Falha ao reiniciar.");
    }
    estado.assentoSelecionado = null;
    limparResultado();
    await carregarAssentos();
    mostrarResultado("Voo reiniciado com sucesso.", "success");
  } catch (erro) {
    tratarErro(erro);
  }
});

carregarAssentos().catch(tratarErro);
