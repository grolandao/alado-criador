<?php
/**
 * Entrega um Pal comprado na loja, pela API do alado-core. PHP 8, só com a extensão curl.
 *
 *   ALADO_USUARIO=loja ALADO_SENHA=... php loja.php compra-1234 <uid> trabalhador      entrega
 *   ALADO_USUARIO=loja ALADO_SENHA=... php loja.php compra-1234                        como está
 *
 * O uid é o que a pessoa vê no jogo com !uid. Não use o nome: ele pode ter espaço, se repetir e mudar.
 *
 * Na sua loja, chame entregarPal() depois do pagamento confirmado, e verPal() de minuto em minuto até o "estado" ser um destes:
 *   entregue                     chegou: feche o pedido
 *   parcial, falhou, conferir    avise um admin: veja "motivo" e "faltou"
 * Enquanto for "fila" ou "criando", chega sozinho. Em "tentar_depois", chame entregarPal() de novo com o MESMO número da compra.
 */
function pedir(string $rota, array $corpo, ?string $token = null): array
{
    $c = curl_init(rtrim(getenv('ALADO_API') ?: 'http://127.0.0.1:8213', '/') . $rota);
    curl_setopt_array($c, [
        CURLOPT_RETURNTRANSFER => true,
        CURLOPT_CONNECTTIMEOUT => 5,
        CURLOPT_TIMEOUT => 20,
        CURLOPT_HTTPHEADER => array_merge(['Content-Type: application/json'], $token ? ["Authorization: Bearer $token"] : []),
        CURLOPT_POSTFIELDS => json_encode($corpo, JSON_UNESCAPED_UNICODE),
    ]);
    $texto = curl_exec($c);
    $dados = is_string($texto) ? json_decode($texto, true) : null;

    return [is_array($dados) ? curl_getinfo($c, CURLINFO_RESPONSE_CODE) : 0, $dados ?? []];
}

function acao(string $nome, array $dados): array
{
    static $token = null; // vale 12 h e morre quando o servidor reinicia

    for ($vez = 1; $vez <= 2; $vez++) {
        if (!$token) {
            [$codigo, $r] = pedir('/v1/login', ['usuario' => getenv('ALADO_USUARIO'), 'senha' => getenv('ALADO_SENHA')]);
            if ($codigo !== 200) {
                return $codigo === 401
                    ? ['estado' => 'conferir', 'motivo' => 'usuário ou senha da API errados']
                    : ['estado' => 'tentar_depois', 'motivo' => $r['mensagem'] ?? 'servidor do jogo fora do ar'];
            }
            $token = $r['dados']['token'];
        }
        [$codigo, $r] = pedir("/v1/acoes/$nome", ['dados' => $dados], $token);
        if ($codigo !== 401) {
            break;
        }
        $token = null; // o servidor reiniciou: entra de novo
    }

    if ($codigo === 200) {
        return $r['dados'];
    }
    $passa = in_array($codigo, [0, 401, 429, 503, 504], true) || in_array($r['erro'] ?? '', ['jogador_offline', 'fila_cheia', 'sem_gravar'], true);

    return ['estado' => $passa ? 'tentar_depois' : 'conferir', 'motivo' => $r['mensagem'] ?? 'sem resposta do servidor'];
}

/** O número da compra vai em "compra": repetir a mesma nunca entrega duas vezes. */
function entregarPal(string $compra, string $uid, array $pal): array
{
    return acao('criador.entregar', ['jogador' => $uid, 'compra' => $compra] + $pal);
}

function verPal(string $compra): array
{
    return acao('criador.entrega', ['compra' => $compra]);
}

/** Estorno: só enquanto está na fila. */
function cancelarPal(string $compra): array
{
    return acao('criador.cancelar', ['compra' => $compra]);
}

if (PHP_SAPI === 'cli' && realpath($argv[0]) === __FILE__) {
    if ($argc !== 2 && $argc !== 4) {
        exit("uso: php loja.php <número da compra> [<uid do jogador> <modelo>]\n");
    }
    $r = $argc === 2 ? verPal($argv[1]) : entregarPal($argv[1], $argv[2], ['modelo' => $argv[3]]);
    echo json_encode($r, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES | JSON_PRETTY_PRINT), "\n";
}
