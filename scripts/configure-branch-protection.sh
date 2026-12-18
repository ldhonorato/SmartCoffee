#!/usr/bin/env sh
# Configura a proteção da branch principal (F02 / issue #2). Executar pelo
# mantenedor, com gh autenticado como administrador do repositório.
#   sh scripts/configure-branch-protection.sh            # prévia (somente leitura)
#   sh scripts/configure-branch-protection.sh --apply    # aplica
# Regras: PR obrigatório, 1 aprovação, check "scaffold" (job da CI) obrigatório
# e atualizado, conversas resolvidas, sem force push nem exclusão.
# Limitação: em repositórios privados de contas gratuitas a API de proteção
# pode responder 403/404 (recurso indisponível no plano); registre na issue #2.
set -eu
REPO="${REPO:-ldhonorato/SmartCoffee}"
BRANCH="${BRANCH:-$(gh api "repos/$REPO" --jq .default_branch)}"

payload=$(cat <<JSON
{
  "required_status_checks": {"strict": true, "contexts": ["scaffold"]},
  "enforce_admins": false,
  "required_pull_request_reviews": {"required_approving_review_count": 1, "dismiss_stale_reviews": true},
  "restrictions": null,
  "required_conversation_resolution": true,
  "allow_force_pushes": false,
  "allow_deletions": false
}
JSON
)

echo "Repositório: $REPO  branch: $BRANCH"
if [ "${1:-}" != "--apply" ]; then
    echo "Prévia das regras (use --apply para aplicar):"
    echo "$payload"
    echo "Proteção atual:"
    gh api "repos/$REPO/branches/$BRANCH/protection" 2>/dev/null || echo "  (sem proteção ou sem permissão de leitura)"
    exit 0
fi
echo "$payload" | gh api --method PUT "repos/$REPO/branches/$BRANCH/protection" --input - >/dev/null
echo "Proteção aplicada. Verificação:"
gh api "repos/$REPO/branches/$BRANCH/protection" --jq '{checks: .required_status_checks.contexts, reviews: .required_pull_request_reviews.required_approving_review_count, force_push: .allow_force_pushes.enabled, deletions: .allow_deletions.enabled, conversations: .required_conversation_resolution.enabled}'
