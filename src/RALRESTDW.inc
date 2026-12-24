{ RALRESTDW_ZEOS: a metade de banco no Delphi usa o Zeos em vez do FireDAC.

  O FireDAC so vem com o Delphi a partir do XE4. Antes dele o RAL fala com o
  AnyDAC, que era um produto pago, ou com o Zeos, entao ali o Zeos e a escolha.
  Do XE4 em diante quem preferir o Zeos define RALRESTDW_ZEOS no pacote e no
  projeto; quem tem o AnyDAC no XE ao XE3 define RALRESTDW_ANYDAC.

  Havia aqui o RDW143, que escolhia a forma do handler de evento entre a do RDW
  2.x e a do 1.4.3. Era uma escolha por pacote instalado: trocar obrigava a
  recompilar tudo e quebrava todo DFM ja ligado.

  As duas formas passaram a ser publicadas ao mesmo tempo, com nomes diferentes
  (OnReplyEvent e OnReplyEventStr), e e o conversor quem aponta o DFM para a
  certa - ver RALRESTDWEvents. Um pacote so atende as duas geracoes.

  Quem ligou o DFM ja nao precisa de diretiva nenhuma. }

{$IFNDEF FPC}
  {$IFNDEF RALRESTDW_ANYDAC}
    {$IF Defined(VER220) or Defined(VER230) or Defined(VER240)}
      {$DEFINE RALRESTDW_ZEOS}
    {$IFEND}
  {$ENDIF}
{$ENDIF}
